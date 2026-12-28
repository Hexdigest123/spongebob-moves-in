/* HEX-280, HEX-303: use whole window pixels and the real input, drawing and
 * menu passes. Optional: patchy_controls_test --pictures FOLDER 640|1280. */
#include "editor.h"
#include "core/day_codec.h"
#include "core/patchy.h"
#include "core/patchy_map.h"
#include "render/boardwalk.h"
#include "render/patchy.h"
#include "render/scenery.h"
#include <rlgl.h>
#include <stdio.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { UP, PRESS, HOLD, RELEASE };
static int mouse, input_key;
static float input_wheel;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mouse == PRESS)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (mouse == PRESS || mouse == HOLD))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && mouse == RELEASE)
#define IsKeyPressed(k) ((k) == input_key)
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) ((k) == input_key)
#define GetMouseWheelMove() input_wheel
#include "platform/input.c"

static Game game;
static Art art;
static Viewport view;
static const char *pictures;

static Action point(float x, float y)
{
    game.pointer = viewport_pointer(view,(Vector2){roundf(x*view.scale),roundf(y*view.scale)});
    return menus(&game,&art,false);
}

static void click(float x, float y, ActionType type)
{
    CHECK(point(x,y).type == type);
    for (mouse = PRESS; mouse <= RELEASE; ++mouse) editor_update(&game,&art,1.f/60);
    mouse = UP;
}

static void show(const char *name)
{
    Action hit = menus(&game,&art,false);
    pose_actors(away_from_town(&game) ? patchy_stage(&game,game.visit.camera) : &game,&art);
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    if (!away_from_town(&game)) {
        draw_landscape(&game,&art);
        draw_boardwalk(&game,boardwalk_state(&game),&art);
        draw_scenery(&game,&art);
        draw_town(&game,&art);
    }
    Action drawn = menus(&game,&art,true);
    CHECK(hit.type == drawn.type && hit.value == drawn.value);
    EndMode2D();
    if (pictures) {
        rlDrawRenderBatchActive();
        Image image = LoadImageFromScreen();
        CHECK(ExportImage(image,TextFormat("%s/%d-%s.png",pictures,view.width,name)));
        UnloadImage(image);
    }
    EndDrawing();
    printf("%d: %s at (%g,%g)\n",view.width,name,game.pointer.x,game.pointer.y);
}

static void start(void)
{
    game_init(&game);
    game.mode = STORY;
    game.local_date = 20261217;
    game.sky_ticks = DAYLIGHT_TICKS/2;
    day_init(&game.day);
    CHECK(day_town(&game.day,&game.town));
}

static void neighborhood(void)
{
    start();
    FirstDay *d = &game.day;
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,22}));
    d->kitchen.coins = 50000;
    d->harvests = 63;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,&game.town,(Object){DAVE_HOME,20,21}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&game.town,(Object){BAKERY,20,9}) && day_expand(d,1));
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
}

static void home_controls(void)
{
    neighborhood();
    FirstDay *d = &game.day;
    d->sectors = 0xffff;
    CHECK(day_build(d,&game.town,(Object){ROCK_HOME,15,1}) && day_build(d,&game.town,(Object){MOAI,10,16}));
    CHECK(patchy_invite(d) && day_valid(d));
    game.city = city_import(d,456);
    CHECK(game.city && city_attach(game.city,d));
    story_neighbors(&game);
    game.camera = (TownCamera){{-553,498},ZOOM_HOME};
    click(905,420,ACT_RESIDENT);
    Rectangle popup = game.activity_box, visit = patchy_button_box(&game);
    CHECK(game.activity_open && !CheckCollisionRecs(popup,visit));
    CHECK(point(1194,498).type == ACT_PATCHY);
    float x = popup.x+popup.width-16, y = popup.y+popup.height-22;
    CHECK(point(x,y).type == ACT_OUTFITS);
    show("outfits");
    click(x,y,ACT_OUTFITS);
    CHECK(game.panel == WARDROBE_PANEL && game.wardrobe == SPONGEBOB);
    editor_action(&game,(Action){ACT_CLOSE,0});

    CHECK(day_tuxedo_start(d) && day_work_enter(d,SQUIDWARD) && work_step(d,TUXEDO_TICKS));
    story_neighbors(&game);
    game.camera = (TownCamera){{-465,273},ZOOM_MAX};
    d->patchy.stage = PATCHY_UNKNOWN;
    CHECK(point(1194,498).type == ACT_TUXEDO_CLAIM);
    d->patchy.stage = PATCHY_INVITED;
    CHECK(point(1194,498).type == ACT_PATCHY);
    bool claimed = false;
    for (int j = 130; j < 700 && !claimed; j += 20)
        for (int i = 160; i < 1280 && !claimed; i += 20)
            if (point(i,j).type == ACT_TUXEDO_CLAIM) {
                CHECK(!CheckCollisionPointRec(game.pointer,visit));
                show("tuxedo");
                click(i,j,ACT_TUXEDO_CLAIM);
                claimed = true;
            }
    CHECK(claimed && outfit_owned(d,OUTFIT_TUXEDO) && game.panel == NO_PANEL);
    city_free(game.city);

    start();
    d->kitchen.coins = 500;
    d->harvests = 63;
    CHECK(day_build(d,&game.town,(Object){PINEAPPLE,11,21}));
    CHECK(day_expand(d,1) && day_start(d,0,LETTUCE));
    game.city = city_import(d,42);
    CHECK(game.city && city_attach(game.city,d));
    story_neighbors(&game);
    day_step(d,2000*SIM_HZ);
    game.camera = (TownCamera){{-21,487},ZOOM_MAX};
    CHECK(point(1194,498).type == ACT_COLLECT);
    CHECK(patchy_invite(d) && point(1194,498).type == ACT_PATCHY);
    Ui ui = {&game,&art,false,true,{ACT_NONE,0}};
    Rectangle bounds[PICKUP_CAPACITY];
    CHECK(pickup_targets(&ui,bounds) > 0);
    Rectangle b = bounds[0];
    Vector2 p = {b.x+b.width/2,b.y+b.height/2};
    CHECK(!CheckCollisionCircleRec(p,b.width/2,visit) && point(p.x,p.y).type == ACT_COLLECT);
    show("lettuce");
    click(p.x,p.y,ACT_COLLECT);
    CHECK(d->kitchen.jobs[0].food == -1 && game.panel == NO_PANEL);
    city_free(game.city);
}

static void treasure_trip(void)
{
    start();
    game.day.kitchen.coins = 500;
    CHECK(day_expand(&game.day,1) && patchy_invite(&game.day) && patchy_arrive(&game.day));
    CHECK(day_patchy_quest(&game.day,NULL));
    CHECK(point(1236,462).type == ACT_PATCHY);
    click(1194,498,ACT_PATCHY);
    patchy_step(&game,45);
}

static void two_chests(void)
{
    treasure_trip();
    game.visit.camera = (TownCamera){{284,1103},ZOOM_MAX};
    CHECK(point(756,128).type == ACT_PATCHY_CHEST);
    click(776,398,ACT_PATCHY_CHEST);
    patchy_step(&game,6);
    game.message_time -= .2f;
    CHECK(game.day.patchy.taken == 4 && game.day.kitchen.coins == 700);
    CHECK(point(756,128).type == ACT_BLOCK);
    show("coins");
    click(756,128,ACT_BLOCK);
    CHECK(game.day.patchy.taken == 4 && game.day.kitchen.coins == 700);
    game.message_time = 0;
    click(756,128,ACT_PATCHY_CHEST);
    CHECK(game.day.patchy.taken == 6 && game.day.kitchen.coins == 925);
}

static void reopen(void)
{
    static uint8_t bytes[DAY_SAVE_BYTES];
    size_t size = day_encode(&game.day,bytes);
    start();
    CHECK(size && day_decode(&game.day,bytes,size) && day_town(&game.day,&game.town));
    game.outfits_seen = game.day.outfits & ~game.day.patchy.unannounced;
    story_neighbors(&game);
    story_camera(&game.camera);
}

static void interrupted_talks(void)
{
    CHECK(patchy_town.invitation_count == 6 && patchy_town.arrival_count == 7);
    for (int page = 0; page < patchy_town.invitation_count; ++page) {
        start();
        CHECK(day_expand(&game.day,1));
        patchy_step(&game,60);
        for (int i = 0; i < page; ++i) click(1090,554,ACT_TALK_NEXT);
        CHECK(!patchy_ready(&game) && patchy_line(&game,0) == patchy_town.invitation+page);
        reopen();
        patchy_step(&game,60);
        CHECK(patchy_line(&game,0) == patchy_town.invitation);
        click(1090,634,ACT_TALK_SKIP);
        CHECK(patchy_ready(&game) && game.dirty);
    }
    for (int page = 0; page < patchy_town.arrival_count; ++page) {
        start();
        CHECK(day_expand(&game.day,1) && patchy_invite(&game.day));
        click(1194,498,ACT_PATCHY);
        patchy_step(&game,45);
        for (int i = 0; i < page; ++i) click(1090,554,ACT_TALK_NEXT);
        CHECK(patchy_line(&game,0) == patchy_town.arrival+page);
        reopen();
        CHECK(game.panel == NO_PANEL && game.day.patchy.stage == PATCHY_VISITED);
        patchy_step(&game,60);
        for (int i = 0; i < patchy_town.arrival_count; ++i) {
            CHECK(game.panel == PATCHY_TALK_PANEL && patchy_line(&game,0) == patchy_town.arrival+i);
            if (!i && !page) show("resumed-arrival");
            click(1090,554,ACT_TALK_NEXT);
        }
        reopen();
        patchy_step(&game,60);
        CHECK(patchy_line(&game,0) == patchy_town.homecoming);
        reopen();
        patchy_step(&game,60);
        CHECK(patchy_line(&game,0) == patchy_town.homecoming);
        int xp = game.day.kitchen.xp, jelly = game.day.jelly;
        click(1090,554,ACT_TALK_NEXT);
        reopen();
        patchy_step(&game,1);
        CHECK(game.day.patchy.stage == PATCHY_REWARDED && game.day.kitchen.xp == xp+25 && game.day.jelly == jelly+10);
    }
    puts("Restarted all 6 invitation pages, 7 arrival pages and the welcome back in order.");
}

static void outfit_away(void)
{
    neighborhood();
    FirstDay *d = &game.day;
    CHECK(day_begin_build(d,&game.town,(Object){MOAI,10,1},0));
    d->kitchen.xp = 1875;
    CHECK(day_valid(d) && patchy_invite(d) && !outfits_step(d));
    story_neighbors(&game);
    click(1194,498,ACT_PATCHY);
    patchy_step(&game,45);
    click(1090,634,ACT_TALK_SKIP);
    click(970,55,ACT_SPEED);
    CHECK(game.fast);
    for (int i = 0; i < 600; ++i) {
        story_build_step(&game,production_ticks(1,game.fast));
        story_outfits(&game);
    }
    CHECK(day_present(d,SQUIDWARD) && outfit_owned(d,OUTFIT_ABRASIVE));
    CHECK(!game.discovery_ticks && d->patchy.unannounced == (1u << OUTFIT_ABRASIVE));
    CHECK(outfit_earn(d,OUTFIT_SANTA));
    story_outfits(&game);
    for (int i = 0; i < 2; ++i) {
        reopen();
        game.panel = PANTRY_PANEL;
        story_outfits(&game);
        CHECK(!game.discovery_ticks);
        game.panel = NO_PANEL;
        story_outfits(&game);
        CHECK(game.discovery_ticks == 5*SIM_HZ && game.new_outfit == OUTFIT_ABRASIVE+1);
    }
    // Saving between scheduling and drawing did not count as showing it.
    CHECK(point(640,555).type == ACT_OUTFITS);
    show("abrasive");
    story_outfit_shown(&game);
    CHECK(d->patchy.unannounced == (1u << OUTFIT_SANTA));
    click(640,555,ACT_OUTFITS);
    CHECK(game.panel == WARDROBE_PANEL && game.wardrobe == SPONGEBOB);
    reopen();
    story_outfits(&game);
    CHECK(game.new_outfit == OUTFIT_SANTA+1 && game.discovery_ticks == 5*SIM_HZ);
    show("second-outfit");
    story_outfit_shown(&game);
    reopen();
    story_outfits(&game);
    CHECK(!game.discovery_ticks && !d->patchy.unannounced);
    patchy_step(&game,60);
    CHECK(patchy_line(&game,0) == patchy_town.homecoming);
}

static void press(int code)
{
    input_key = code;
    editor_update(&game,&art,1.f/60);
    input_key = 0;
}

static void pointer_event(int event, int x, int y)
{
    point(x,y);
    mouse = event;
    editor_update(&game,&art,1.f/60);
    mouse = UP;
}

static void drag_map(int x, int y, int dx, int dy)
{
    pointer_event(PRESS,x,y);
    CHECK(game.pressed && game.over_world);
    pointer_event(HOLD,x+dx,y+dy);
    CHECK(game.panning);
    pointer_event(RELEASE,x+dx,y+dy);
    CHECK(!game.panning && !game.pressed);
}

static void zoom_map(int steps)
{
    point(640,360);
    input_wheel = steps > 0 ? 1 : -1;
    for (int i = 0; i < abs(steps); ++i) editor_update(&game,&art,1.f/60);
    input_wheel = 0;
}

static void visit_frame(int button, float dt)
{
    mouse = button;
    editor_update(&game,&art,dt);
    mouse = UP;
    patchy_step(&game,sim_advance(&game.clock,dt,false));
}

static void last_message_frame(bool moai, int hz)
{
    treasure_trip();
    int x = moai ? 900 : 756, y = moai ? 196 : 128;
    if (moai) {
        drag_map(1060,500,-448,-304);
        zoom_map(-2);
        click(640,430,ACT_PATCHY_CHEST);
    } else {
        game.visit.camera = (TownCamera){{284,1103},ZOOM_MAX};
        click(776,398,ACT_PATCHY_CHEST);
    }
    CHECK(game.message_time == 2.5f && game.day.kitchen.coins == 700 && game.day.patchy.taken == 4);
    if (moai) {
        drag_map(400,540,260,-156);
        CHECK(point(x,y).type == ACT_PATCHY_CHEST);
        click(894,164,ACT_PATCHY_THING);
        CHECK(game.visit.thing && !strcmp(patchy_town.things[game.visit.thing-1].name,"Easter Island Moai"));
    }
    // At 60 Hz the plank is still opaque 10 ms before the message expires.
    // For the toast, cross expiry by 1 ms at each frame rate.
    float dt = 1.f/hz, left = moai && hz == 60 ? .010f : dt-.001f;
    while (game.message_time > left+dt) visit_frame(UP,dt);
    visit_frame(UP,game.message_time-left);
    CHECK(game.message_time > 0 && game.message_time < dt && point(x,y).type == ACT_BLOCK);
    char name[32];
    snprintf(name,sizeof name,"%s-%d-covered",moai ? "moai" : "toast",hz);
    show(name);
    visit_frame(PRESS,dt);
    CHECK(game.pressed && game.pressed_action.type == ACT_BLOCK && !game.over_world);
    CHECK(!game.message_time && point(x,y).type == ACT_PATCHY_CHEST);
    for (int i = 0; i < 3; ++i) {
        visit_frame(HOLD,dt);
        CHECK(game.pressed && !game.panning && game.pressed_action.type == ACT_BLOCK);
        CHECK(game.day.kitchen.coins == 700 && game.day.patchy.taken == 4);
    }
    visit_frame(RELEASE,dt);
    CHECK(!game.pressed && game.day.kitchen.coins == 700 && game.day.patchy.taken == 4);
    CHECK(patchy_chests(&game.day,game.local_date) == 3);
    snprintf(name,sizeof name,"%s-%d-released",moai ? "moai" : "toast",hz);
    show(name);
    click(x,y,ACT_PATCHY_CHEST);
    CHECK(game.message_time == 2.5f && game.day.kitchen.coins == 925 && game.day.patchy.taken == 6);
    CHECK(!day_patchy_claim(&game.day,game.local_date,1,NULL));
    printf("%s %d Hz: blocked through release 700/4, fresh click 925/6\n",moai ? "Moai" : "Toast",hz);
}

static void chest_changes(void)
{
    treasure_trip();
    game.visit.camera = (TownCamera){{284,1103},ZOOM_MAX};
    CHECK(point(756,128).type == ACT_PATCHY_CHEST);
    visit_frame(PRESS,.01f);
    editor_message(&game,"+200 coins for your town!");
    visit_frame(HOLD,.01f);
    CHECK(point(756,128).type == ACT_BLOCK);
    visit_frame(RELEASE,.01f);
    CHECK(!game.day.patchy.taken && game.day.kitchen.coins == 500);
    game.message_time = .01f;
    TownCamera camera = game.visit.camera;
    pointer_event(PRESS,756,128);
    pointer_event(HOLD,726,142);
    pointer_event(RELEASE,726,142);
    CHECK(!memcmp(&game.visit.camera,&camera,sizeof camera) && !game.day.patchy.taken);
    pointer_event(PRESS,756,128);
    CHECK(game.pressed_action.type == ACT_PATCHY_CHEST);
    editor_cancel_pointer(&game);
    pointer_event(RELEASE,756,128);
    CHECK(!game.day.patchy.taken && game.day.kitchen.coins == 500);

    // A chest can occupy exactly the same spot on two consecutive days.
    game.local_date = 20261231;
    Cell c;
    CHECK(patchy_chest(&game,2,&c));
    game.visit.camera = (TownCamera){project(c.x,c.y),ZOOM_HOME};
    pointer_event(PRESS,640,346);
    CHECK(game.pressed_action.type == ACT_PATCHY_CHEST && game.pressed_action.value == 2);
    game.local_date = 20270101;
    CHECK(point(640,346).type == ACT_PATCHY_CHEST && point(640,346).value == 2);
    pointer_event(RELEASE,640,346);
    CHECK(!game.day.patchy.taken && game.day.kitchen.coins == 500);
    click(640,346,ACT_PATCHY_CHEST);
    CHECK(game.day.patchy.date == game.local_date && game.day.patchy.taken == 4);
}

static void covered(int x, int y, const char *label)
{
    int coins = game.day.kitchen.coins;
    click(x,y,ACT_BLOCK);
    CHECK(!game.day.patchy.taken && game.day.kitchen.coins == coins);
    CHECK(point(x,y).type == ACT_BLOCK);
    show(label);
}

static void exposed(int x, int y)
{
    const int coins = game.day.kitchen.coins;
    CHECK(!game.day.patchy.taken && point(x,y).value == 1);
    click(x,y,ACT_PATCHY_CHEST);
    CHECK(game.day.patchy.taken == 2 && game.day.kitchen.coins == coins+patchy_reward(game.local_date,1).coins);
    CHECK(!day_patchy_claim(&game.day,game.local_date,1,NULL));
    printf("Exposed chest 1: %d -> %d, mask 2\n",coins,game.day.kitchen.coins);
}

static void visit_overlays(void)
{
    for (int example = 0; example < 3; ++example) {
        neighborhood();
        game.day.kitchen.xp = 1866;
        CHECK(day_begin_build(&game.day,&game.town,(Object){MOAI,10,1},0) && patchy_invite(&game.day));
        story_neighbors(&game);
        if (example == 2) game.local_date = 20261219;
        click(1226,466,ACT_PATCHY);
        patchy_step(&game,45);
        press(KEY_ESCAPE);
        if (example == 2) {
            drag_map(920,620,-128,-528);
            zoom_map(-2);
            CHECK(game.visit.camera.center.x == 32 && game.visit.camera.center.y == 1232);
            CHECK(point(640,352).type == ACT_PATCHY_CHEST);
            click(584,390,ACT_PATCHY_THING);
            CHECK(game.visit.thing && !strcmp(patchy_town.things[game.visit.thing-1].name,"Payphone"));
            covered(640,352,"payphone");
            click(584,390,ACT_PATCHY_THING); // Still possible to cycle.
            int x = 20;
            while (x < 1280 && point(x,400).type != ACT_PATCHY_GROUND) x += 10;
            CHECK(x < 1280);
            click(x,400,ACT_PATCHY_GROUND);
            exposed(640,352);
            continue;
        }
        click(970,56,ACT_SPEED);
        drag_map(920,620,-380,-400);
        zoom_map(3);
        drag_map(640,360,20,2);
        drag_map(640,360,-20,0);
        CHECK(game.visit.camera.center.x == 284 && game.visit.camera.center.y == 1103);
        if (example == 1) {
            CHECK(point(756,140).type == ACT_PATCHY_CHEST);
            drag_map(660,320,470,26);
            covered(1226,166,"disabled-zoom");
            drag_map(660,320,-470,-26);
            drag_map(660,104,-116,528);
            covered(640,668,"counter");
            CHECK(point(640,698).type == ACT_BLOCK);
            drag_map(660,620,116,-528);
            drag_map(660,320,120,-64);
            CHECK(game.visit.camera.center.x == 224 && game.visit.camera.center.y == 1135);
            covered(890,58,"title");
            CHECK(point(430,60).type == ACT_BLOCK && point(522,58).type != ACT_BLOCK);
            drag_map(660,320,-120,64);
            exposed(770,122);
            continue;
        }
        // A live construction triggers the level banner between press and release.
        CHECK(point(756,140).type == ACT_PATCHY_CHEST);
        pointer_event(PRESS,756,140);
        for (int i = 0; i < 500 && !game.level_ticks; ++i)
            story_build_step(&game,production_ticks(1,game.fast));
        CHECK(game.level_ticks && game.message_time > 0 && game.day.kitchen.xp == 1876);
        int coins = game.day.kitchen.coins;
        pointer_event(RELEASE,756,140);
        CHECK(!game.day.patchy.taken && game.day.kitchen.coins == coins);
        covered(756,140,"level-with-toast");
        CHECK(point(620,202).type == ACT_BLOCK && point(620,174).type != ACT_BLOCK);
        game.message_time = 0;
        game.level_slots = 0;
        covered(756,140,"level-only");
        CHECK(point(340,140).type == ACT_BLOCK && point(700,168).type == ACT_BLOCK);
        CHECK(point(214,140).type != ACT_BLOCK && point(934,140).type != ACT_BLOCK);
        game.level_ticks = 1;
        covered(756,140,"level-fading");
        game.level_ticks = SIM_HZ;
        game.level_slots = 1;
        CHECK(point(214,140).type == ACT_BLOCK && point(1058,140).type == ACT_BLOCK);
        covered(756,140,"level-with-job");
        game.level_bonus = (Payout){0};
        CHECK(point(340,140).type != ACT_BLOCK && point(420,140).type == ACT_BLOCK);
        covered(756,140,"job-only");
        game.level_ticks = 1;
        pointer_event(PRESS,756,140);
        game.level_ticks = 0;
        pointer_event(RELEASE,756,140);
        CHECK(!game.day.patchy.taken && game.day.kitchen.coins == coins);
        exposed(756,140);
    }
}

static void arrival_controls(void)
{
    start();
    CHECK(day_expand(&game.day,1) && patchy_invite(&game.day));
    click(1194,498,ACT_PATCHY);
    patchy_step(&game,45);
    CHECK(game.visit.line == 1);
    // Visit again before the interrupted arrival restarts at home.
    reopen();
    click(1194,498,ACT_PATCHY);
    patchy_step(&game,45);
    CHECK(game.visit.line == 1 && patchy_line(&game,0) == patchy_town.arrival);
    Cell c;
    CHECK(patchy_chest(&game,0,&c));
    game.visit.camera = (TownCamera){project(c.x,c.y),ZOOM_HOME};
    TownCamera before = game.visit.camera;
    click(640,346,ACT_BLOCK);
    CHECK(!game.over_world && !game.day.patchy.taken);
    show("arrival");
    input_wheel = 1;
    press(KEY_EQUAL);
    input_wheel = 0;
    press(KEY_LEFT);
    press(KEY_HOME);
    mouse = PRESS;
    editor_update(&game,&art,.01f);
    mouse = HOLD;
    point(730,400);
    editor_update(&game,&art,.01f);
    CHECK(!game.panning);
    mouse = RELEASE;
    editor_update(&game,&art,.01f);
    mouse = UP;
    CHECK(!memcmp(&game.visit.camera,&before,sizeof before) && game.visit.line == 1);
    press(KEY_ENTER);
    CHECK(game.visit.line == 2);
    click(80,48,ACT_PATCHY_HOME);
    CHECK(game.visit.phase == VISIT_RETURNING && !game.day.patchy.notice);
    reopen();
    patchy_step(&game,60);
    CHECK(patchy_line(&game,0) == patchy_town.homecoming);
    press(KEY_ESCAPE);
    patchy_step(&game,1);
    CHECK(game.day.patchy.stage == PATCHY_REWARDED);
    click(1194,498,ACT_PATCHY);
    patchy_step(&game,45);
    CHECK(!game.visit.line);
    press(KEY_EQUAL);
    CHECK(game.visit.camera.zoom == ZOOM_HOME+1);
}

static void inspect(float x, float y, const char *name)
{
    click(x,y,ACT_PATCHY_THING);
    CHECK(game.visit.thing);
    const char *found = patchy_town.things[game.visit.thing-1].name;
    printf("(%g,%g) selected %s\n",game.pointer.x,game.pointer.y,found);
    CHECK(!strcmp(found,name));
}

static void names(void)
{
    game.visit.camera = (TownCamera){project(4,40),ZOOM_HOME};
    inspect(591,138,"Fun House");
    show("fun-house");
    game.level_ticks = SIM_HZ;
    editor_message(&game,"+200 coins for your town!");
    show("stacked");
    game.level_ticks = 0;
    game.message_time = 0;
    game.visit.camera = (TownCamera){project(36,38),ZOOM_MAX};
    inspect(640,334,"Hospital");
    show("hospital");
    inspect(640,334,"Ship In Bottle");
    show("bottle");
    inspect(640,334,"Hospital");
    game.visit.camera = (TownCamera){project(24,30),ZOOM_HOME};
    inspect(620,704,"Jail");
    show("jail");
    game.visit.camera = (TownCamera){project(29,28),ZOOM_MAX};
    inspect(640,340,"Pirate Flag");
    inspect(640,340,"Fortune Teller's Table");
    show("fortune");
    press(KEY_ESCAPE);
    CHECK(game.visit.phase == VISIT_RETURNING);
}

// Two ordinary drags from the overview to the western pan limit. No review
// camera: the rides at x=0 and the chest at y=47 must be reachable from here.
static void pier_stop(int row, int zoom)
{
    press(KEY_HOME);
    Vector2 target = project(2,row);
    int dx = (game.visit.camera.center.x-target.x)/2;
    int dy = (game.visit.camera.center.y-target.y)/2;
    for (int i = 0; i < 2; ++i) drag_map(200,360,dx,dy);
    zoom_map(zoom-ZOOM_HOME);
    TownCamera c = game.visit.camera;
    CHECK(c.center.x == target.x && c.center.y == target.y && c.zoom == zoom);
}

static void pier_controls(void)
{
    static const Cell lots[] = {{0,26},{4,29},{0,31},{0,34},{0,40},{0,45}};
    static const int rows[] = {28,30,32,35,42,45};
    start();
    game.local_date = 20261228;
    CHECK(day_expand(&game.day,1) && patchy_invite(&game.day));
    const TownCamera home = game.camera;
    click(1194,498,ACT_PATCHY);
    patchy_step(&game,45);
    click(1090,634,ACT_TALK_SKIP);
    const FirstDay before = game.day;
    for (int i = 0; i < 6; ++i) {
        int index = patchy_thing_at(&patchy_town,lots[i]);
        CHECK(index >= 0);
        const PatchyThing *t = &patchy_town.things[index];
        game.clock.ticks += 37;
        game.sky_ticks = i%2 ? DAYLIGHT_TICKS+20*SIM_HZ : DAYLIGHT_TICKS/2;
        pier_stop(rows[i],i%2 ? ZOOM_MAX : ZOOM_HOME);
        const Game *stage = patchy_stage(&game,game.visit.camera);
        HomeView homes = visible_homes(stage,&art,view_bounds());
        bool picked = false;
        for (size_t j = 0; j < homes.count; ++j) {
            HomeSprite s = homes.items[j];
            if (s.thing != t && !(s.ride && t->kind == PATCHY_RIDE && (int)s.ride->kind == t->picture)) continue;
            for (int y = 3; y < 9 && !picked; ++y)
                for (int x = 3; x < 9 && !picked; ++x) {
                    Action a = point(s.box.x+x*s.box.width/10,s.box.y+y*s.box.height/10);
                    if (a.type != ACT_PATCHY_THING || a.value != index) continue;
                    inspect(game.pointer.x,game.pointer.y,t->name);
                    CHECK(game.visit.thing == index+1);
                    picked = true;
                }
        }
        free_home_view(homes);
        CHECK(picked);
        char label[32];
        snprintf(label,sizeof label,"pier-%d",i);
        show(label);
    }
    CHECK(!memcmp(&game.day,&before,sizeof before));
    pier_stop(45,ZOOM_MIN);
    Cell c;
    CHECK(patchy_chest(&game,0,&c) && c.x == 6 && c.y == 47);
    Vector2 p = cell_screen(game.visit.camera,c.x,c.y);
    click(p.x,p.y-10,ACT_PATCHY_CHEST);
    CHECK(game.day.patchy.taken == 1 && game.day.kitchen.coins == before.kitchen.coins+patchy_reward(game.local_date,0).coins);
    show("water-chest");
    click(86,58,ACT_PATCHY_HOME);
    patchy_step(&game,45);
    CHECK(!game.panel && !memcmp(&game.camera,&home,sizeof home));
    patchy_step(&game,60);
    click(1090,554,ACT_TALK_NEXT);
    patchy_step(&game,1);
    CHECK(game.day.jelly == before.jelly+10 && game.day.kitchen.xp == before.kitchen.xp+25);
    CHECK(!day_patchy_quest(&game.day,NULL) && !day_patchy_claim(&game.day,game.local_date,0,NULL));
}

int main(int argc, char **argv)
{
    CHECK(argc == 1 || argc == 2 || (argc == 4 && !strcmp(argv[1],"--pictures")));
    int width = argc == 1 ? VIEW_W : atoi(argv[argc-1]);
    CHECK(width == 640 || width == VIEW_W);
    if (argc == 4) pictures = argv[2];
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(width,width*9/16,"Patchy controls");
    if (!IsWindowReady()) return 77;
    view = viewport_fit(width,width*9/16);
    CHECK(art_load(&art) && patchy_load(&art));
    home_controls();
    two_chests();
    const int rates[] = {10,30,60};
    for (int i = 0; i < 3; ++i) {
        last_message_frame(true,rates[i]);
        last_message_frame(false,rates[i]);
    }
    chest_changes();
    interrupted_talks();
    outfit_away();
    visit_overlays();
    arrival_controls();
    names();
    pier_controls();
    unload_outline();
    art_unload(&art);
    CloseWindow();
    return 0;
}
