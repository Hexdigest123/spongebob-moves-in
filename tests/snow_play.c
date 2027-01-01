/* HEX-790. Drive the real menus, input, saves, calendar and street in the same
 * neighborhood as snow_walk_test. Only the long waits between shots are cut. */
#include "core/city_internal.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "dialogue.h"
#include "editor.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "ui/widgets.h"

#include <limits.h>
#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { UP, PRESS, HOLD, RELEASE };
static int mouse, key;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mouse == PRESS)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (mouse == PRESS || mouse == HOLD))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && mouse == RELEASE)
#define IsKeyPressed(k) ((k) == key)
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) false
#define GetMouseWheelMove() 0
#include "platform/input.c"

static Game game;
static FirstDay *const day = &game.day;
static Art art;
static const char *output;
static int frames;
static bool film;

#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr,"%s:%d: step %d, panel %d, scene %d, tick %llu: %s (%s)\n", \
            __FILE__,__LINE__,day->snow.step,game.panel,game.talk_scene, \
            (unsigned long long)game.clock.ticks,#x,game.message); exit(EXIT_FAILURE); \
} } while (0)

static void frame(Vector2 at, int button)
{
    game.pointer = at;
    mouse = button;
    editor_update(&game,&art,1.f/60);
    mouse = UP;
}

static void click(Vector2 at)
{
    for (int i = PRESS; i <= RELEASE; ++i) frame(at,i);
}

static void press(int code)
{
    key = code;
    editor_update(&game,&art,1.f/60);
    key = 0;
}

static void choose(ActionType type, int value)
{
    for (int y = 10; y < VIEW_H; y += 20) {
        for (int x = 10; x < VIEW_W; x += 20) {
            game.pointer = (Vector2){x,y};
            Action a = menus(&game,&art,false);
            if (a.type != type || (value != INT_MIN && value != a.value)) continue;
            click(game.pointer);
            return;
        }
    }
    fprintf(stderr,"Missing control %d, value %d\n",type,value);
    CHECK(false);
}

static void live(int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        ++game.clock.ticks;
        if (game.message_time > 0) game.message_time -= 1.f/SIM_HZ;
        mood_step(&game,1);
        season_live(&game,1,false);
        animate_steps(&game,1);
        day_wish_step(day,1);
        city_street_step(game.city,1,game.fast);
        day_advance(day,1,game.fast);
        companion_step(&game,1);
        encounter_step(&game,1);
    }
    CHECK(day_valid(day));
}

static void view_town(void)
{
    game.camera = (TownCamera){project(16.5f,24.5f),ZOOM_HOME+1};
    game.camera.center.y -= 30;
    game.camera.center.x -= 16;
}

static void enter(City *city, int date)
{
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    game.bubbles = false;
    game.walk_seed = 1357;
    game.sky_ticks = 300*SIM_HZ;
    game.local_date = date;
    game.city = city;
    CHECK(city && city_attach(city,day) && day_town(day,&game.town) && city_validate_layout(city,&game.town));
    game.outfits_seen = day->outfits;
    story_neighbors(&game);
    view_town();
    season_opened(&game);
    CHECK(day_valid(day));
}

static void start_town(FirstDay initial)
{
    enter(city_import(&initial,11),20261205);
}

static void save_and_reload(void)
{
    const char *path = TextFormat("snow-play-test.town%d",1+day->snow.step%SAVE_COUNT);
    SnowWars before = day->snow;
    City *city = NULL;
    CHECK(city_slot_save(game.city,path));
    CHECK(city_slot_load(&city,path,11) && !remove(path));
    enter(city,game.local_date);
    CHECK(!memcmp(&before,&day->snow,sizeof before));
}

static void shot(const char *name)
{
    game.pointer = (Vector2){-50,-50};
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    menus(&game,&art,true);
    rlDrawRenderBatchActive();
    if (output) {
        Image image = LoadImageFromScreen();
        CHECK(image.width == VIEW_W && image.height == VIEW_H);
        CHECK(ExportImage(image,TextFormat("%s/%s.png",output,name)));
        UnloadImage(image);
    }
    EndDrawing();
}

static void take(int ticks, const char *picture)
{
    if (film) {
        for (int i = 0; i < ticks; ++i) {
            char file[24];
            snprintf(file,sizeof file,"%04d",frames++);
            live(1);
            shot(file);
        }
    } else {
        live(ticks);
        if (picture) shot(picture);
    }
}

static void expect(int scene)
{
    for (int i = 0; i < 15*SIM_HZ && game.panel == NO_PANEL; ++i) live(1);
    CHECK(game.panel == TALK_PANEL && game.talk_scene == scene && !game.talk_index);
}

static void listen(int scene)
{
    expect(scene);
    if (scene == TALK_SNOW) take(55,"1-start");
    for (int i = 0; story_line(scene,i); ++i) {
        CHECK(game.panel == TALK_PANEL && game.talk_index == i);
        if (scene == TALK_SNOW && i == 5) take(44,"tuna");
        if (scene == TALK_SNOW_EUREKA && !i) take(95,"eureka");
        press(KEY_ENTER);
    }
    CHECK(game.panel != TALK_PANEL && game.talk_pause == TALK_PAUSE);
}

static void open_snow(void)
{
    if (game.panel == SNOW_PANEL) return;
    if (game.panel == NO_PANEL) {
        Rectangle box = season_button_box();
        click((Vector2){box.x+48,box.y+44});
    }
    if (game.panel == SEASON_PANEL) choose(ACT_SNOW,0);
    CHECK(game.panel == SNOW_PANEL);
}

static void send(int row)
{
    open_snow();
    int id = snow_goal(day)->tasks[row], who = snow_tasks[id].who;
    for (int i = 0; i < 30*SIM_HZ && !snow_can_send(&game,who); ++i) live(1);
    CHECK(snow_can_send(&game,who));
    choose(ACT_SNOW_START,id);
    CHECK(snow_task(day,who) == &snow_tasks[id] && game.dirty && !day_idle(day,who));
}

static void put(Cell cell, int kind)
{
    CHECK(game.tool == PLACE && game.preview.kind == kind && game.panel == NO_PANEL);
    if (kind == FORT_SQUIDWARD) {
        press(KEY_F);
        CHECK(!game.preview_flipped && !catalog_flippable(kind));
    }
    game.camera = (TownCamera){project(cell.x,cell.y),ZOOM_HOME+1};
    for (int i = 0; i < 81; ++i) {
        Vector2 p = cell_screen(game.camera,cell.x+i%9-3,cell.y+i/9-3);
        frame(p,UP);
        if (!game.over_world || game.preview.x != cell.x || game.preview.y != cell.y) continue;
        CHECK(preview_result(&game) == PLACE_OK);
        click(p);
        CHECK(game.pinned);
        choose(ACT_CONFIRM,INT_MIN);
        CHECK(game.tool == BROWSE && game.dirty && city_at(game.city,cell));
        CHECK(day_valid(day) && city_validate_layout(game.city,&game.town));
        return;
    }
    CHECK(false);
}

static void fort_view(void)
{
    game.camera = (TownCamera){project(day->snow.x+.5f,day->snow.y+.5f),ZOOM_HOME+2};
    game.camera.center.y -= 114;
}

static void fort_menu(void)
{
    fort_view();
    int index = snow_fort_index(day,&game.town);
    CHECK(index >= 0);
    Rectangle box = object_box(&game,&art,game.town.objects[index],0);
    for (int i = 0; i < 90; ++i) {
        Vector2 at = {box.x+box.width*(.1f+.09f*(i%10)),box.y+box.height*(.2f+.08f*(i/10))};
        frame(at,UP);
        if (!game.over_world || game.hovered != index || menus(&game,&art,false).type != ACT_NONE) continue;
        click(at);
        CHECK(game.panel == DECOR_PANEL && game.decor_index == index);
        return;
    }
    CHECK(false);
}

static void fort_controls(void)
{
    fort_menu();
    choose(ACT_MOVE,snow_fort_index(day,&game.town));
    put((Cell){14,21},FORT_SQUIDWARD);
    int left = day->snow.rent;
    CHECK(day_rent_step(day,left) && !day->snow.rent);
    fort_view();
    int coins = day->kitchen.coins;
    choose(ACT_FORT_RENT,0);
    CHECK(day->snow.rent == FORT_RENT_TICKS && day->kitchen.coins == coins+180);
    fort_menu();
    choose(ACT_FORT_STORE,0);
    CHECK(day->snow.fort == FORT_STORED && game.panel == NO_PANEL);
    live(30);
    CHECK(day->snow.rent == FORT_RENT_TICKS);
    save_and_reload();
    press(KEY_B);
    choose(ACT_BUILD_PAGE,2);
    choose(ACT_BUILD_PAGE,STORAGE_PAGE);
    choose(ACT_SNOW_PLACE,FORT_SQUIDWARD);
    put((Cell){14,21},FORT_SQUIDWARD);
    CHECK(day->snow.rent == FORT_RENT_TICKS);
}

static void jobs(int step)
{
    const SnowGoal *goal = snow_goal(day);
    bool war = step == 10 || step == 14;
    int rows = 0;
    while (rows < SNOW_ROWS && goal->tasks[rows]) ++rows;
    for (int round = 0; round < (war ? 2 : 1); ++round) {
        int people[SNOW_HANDS], count = 0;
        for (int i = 0; i < rows; ++i) {
            if (war && (i == 6 ? step == 14 || round : i%2 != round)) continue;
            send(i);
            people[count++] = snow_tasks[goal->tasks[i]].who;
        }
        if (step == 13) return;
        if (step == 10 && !round) live(56);
        if (step == 14 && !round) {
            live(SNOW_TRAVEL);
            CHECK(snow_job(day,PLANKTON).phase == WORK_INSIDE);
            take(72,"4-panel");
        }
        if (game.panel == SNOW_PANEL) press(KEY_ESCAPE);
        CHECK(game.panel == NO_PANEL);
        live(210);
        if (step == 10 && !round) {
            view_town();
            game.camera.zoom = ZOOM_HOME;
            game.camera.center.x -= 36;
            live(299);
            take(122,"2-war");
        }
        if (step == 18) {
            fort_view();
            game.camera.zoom = ZOOM_HOME+1;
            game.sky_ticks = 750*SIM_HZ;
            live(178);
            take(95,"fort-attack");
        }
        int who = people[0];
        if (step == 1) {
            Vector2 at = game.walkers[who].position;
            game.camera = (TownCamera){project(at.x,at.y),ZOOM_HOME};
            choose(ACT_SNOW,who);
            CHECK(game.panel == SNOW_PANEL);
            press(KEY_ESCAPE);
        }
        season_run(day,snow_hand(day,who)->ticks-1);
        live(SNOW_TRAVEL+12);
        for (int i = 0; i < count; ++i) {
            who = people[i];
            CHECK(snow_job(day,who).phase == WORK_READY);
            if (step == 1) {
                Vector2 at = game.walkers[who].position;
                game.camera = (TownCamera){project(at.x,at.y),ZOOM_HOME};
            } else open_snow();
            choose(ACT_SNOW_CLAIM,who);
            CHECK(!snow_hand(day,who));
        }
    }
    if (step == 14) {
        CHECK(day->snow.done == 63 && snow_hand(day,PLANKTON)->ticks > 0);
        season_run(day,INT_MAX);
        open_snow();
        choose(ACT_SNOW_CLAIM,PLANKTON);
        CHECK(!day->snow.fort);
        listen(TALK_SNOW_EUREKA);
    }
}

static void through_story(const FirstDay *stages)
{
    start_town(stages[0]);
    listen(TALK_WINTER);
    CHECK(game.panel == SEASON_PANEL);
    live(6*SIM_HZ);
    CHECK(game.talk_pause == TALK_PAUSE);
    press(KEY_ESCAPE);
    live(TALK_PAUSE-1);
    CHECK(game.panel == NO_PANEL);
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    for (int i = 1; i <= SNOW_STEPS; ++i) {
        listen(TALK_SNOW+i-1);
        CHECK(day->snow.step == i && game.panel == SNOW_PANEL);
        int kind = snow_goal(day)->gift;
        save_and_reload();
        open_snow();
        if (kind) {
            choose(ACT_SNOW_PLACE,kind);
            put(kind == PINK_CORAL_TREE ? (Cell){12,28} : kind == SILVER_TREE ? (Cell){20,18} :
                (Cell){23,18},kind);
            if (kind == FORT_SQUIDWARD) {
                fort_view();
                take(77,"3-fort");
            } else if (kind == PINK_CORAL_TREE) take(40,"pink");
        } else jobs(i);
        CHECK(day->snow.step == i+1 && day_valid(day));
    }
    listen(TALK_SNOW_END);
    CHECK(!snow_dialogue(day) && day->kitchen.coins == coins+1750 && day->kitchen.xp == xp+889);
    if (film) CHECK(frames == 600);
    if (output) return;
    fort_controls();
    open_snow();
    // Rent visits must finish even while the player is choosing a pair.
    CHECK(day->visits[SANDY]);
    for (int i = 0; i < 120*SIM_HZ && (!snow_can_send(&game,SANDY) || !snow_can_send(&game,KRABS)); ++i)
        live(1);
    CHECK(snow_can_send(&game,SANDY) && snow_can_send(&game,KRABS));
    choose(ACT_SNOW_PICK,KRABS);
    choose(ACT_SNOW_FIGHT,SANDY);
    CHECK(game.panel == NO_PANEL && snow_partner(day,KRABS) == SANDY);
    game.fast = true;
    int rent = day->snow.rent;
    live(SIM_HZ);
    CHECK(day->snow.fight_ticks == SNOW_FIGHT_TICKS-SIM_HZ && day->snow.rent == rent-20*SIM_HZ);
    season_run(day,INT_MAX);
    open_snow();
    choose(ACT_SNOW_CLAIM,SANDY);
    choose(ACT_SNOW_CLAIM,KRABS);
    CHECK(day->snow.fight_pause == ACTIVITY_COOLDOWN_TICKS);
}

static int leap_alpha(Vector2 at)
{
    pose_actors(&game,&art);
    RenderTexture2D target = LoadRenderTexture(VIEW_W,VIEW_H);
    BeginTextureMode(target);
    ClearBackground(BLANK);
    draw_actor(&art,PLANKTON,resident_box(&game,PLANKTON),encounter_left(&game,PLANKTON),WHITE);
    EndTextureMode();
    Image solo = LoadImageFromTexture(target.texture);
    int alpha = GetImageColor(solo,at.x,VIEW_H-1-at.y).a;
    UnloadImage(solo);
    UnloadRenderTexture(target);
    return alpha;
}

static int leap_gold(Vector2 at)
{
    game.pointer = at;
    BeginDrawing();
    ClearBackground(BLACK);
    draw_town(&game,&art);
    rlDrawRenderBatchActive();
    Image town = LoadImageFromScreen();
    EndDrawing();
    int gold = 0;
    for (int y = 180; y < 375; ++y)
        for (int x = 550; x < 720; ++x) {
            Color c = GetImageColor(town,x,y);
            if (c.r > 240 && c.g > 190 && c.g < 220 && c.b < 100) ++gold;
        }
    UnloadImage(town);
    return gold;
}

// At this mark the Chum Bucket is behind both the leap and the empty space
// underneath. Sample the actor alone, then look for the hover outline in town.
static void check_leap_pixels(Vector2 at, bool body)
{
    int alpha = leap_alpha(at);
    CHECK(body ? alpha > 200 : !alpha);
    int gold = leap_gold(at);
    CHECK(body ? gold > 50 : gold < 10);
    Action hit = menus(&game,&art,false);
    CHECK(body ? hit.type == ACT_RESIDENT && hit.value == PLANKTON : hit.type == ACT_NONE);
}

static void airborne_clicks(FirstDay initial)
{
    season_told(&initial);
    for (int test = 0; test < 4; ++test) {
        start_town(initial);
        send(6); // 3818, Pineapple
        if (game.panel == SNOW_PANEL) press(KEY_ESCAPE);
        live(134);
        const Thrower *t = &game.snowballs.throwers[PLANKTON];
        CHECK(t->frame == 36 && game.panel == NO_PANEL);
        Vector2 p = game.walkers[PLANKTON].position;
        game.camera = (TownCamera){project(p.x,p.y),ZOOM_MAX};
        game.camera.center.y -= 40;
        if (test == 3) {
            pose_actors(&game,&art);
            choose(ACT_SNOW,PLANKTON);
            CHECK(game.panel == SNOW_PANEL);
            continue;
        }
        bool body = test != 1;
        Vector2 at = {640,body ? 268 : 392};
        check_leap_pixels(at,body);
        frame(at,PRESS);
        CHECK(game.pressed && (body ? game.pressed_action.type == ACT_RESIDENT &&
              game.pressed_action.value == PLANKTON : game.hovered == day_lot_index(day,CHUM_LOT)));
        live(1);
        CHECK(t->frame == 37 && snow_thrown(t));
        check_leap_pixels(at,body);
        if (test == 2) {
            // Hold until the thrower has landed and left the pointer.
            frame(at,HOLD);
            live(23);
            pose_actors(&game,&art);
            CHECK(menus(&game,&art,false).type == ACT_NONE);
        }
        frame(at,RELEASE);
        if (body) CHECK(game.panel == NO_PANEL && game.focus_who == PLANKTON &&
                        game.activity_open && strstr(game.message,"busy with Snow Wars"));
        else CHECK(game.panel == PRODUCTION_PANEL && game.station == CHUM_GRILL);
    }
}

// Unlock housing in the 3818 neighborhood, then put the fight on signed
// land so the only things competing at the leap are the two real sprites.
static CityId tower_street(FirstDay initial, Cell tower)
{
    season_told(&initial);
    initial.kitchen.xp = passport_xp(PASSPORT_LAST);
    initial.kitchen.coins = 500000;
    start_town(initial);
    const Object sites[] = {
        {BOATING_SCHOOL,0,0},{PUFF_HOME,6,0},{MUSEUM,9,0},{JUDY_HOME,14,0},{HARRY_HOME,16,0},
        {POLICE_STATION,18,0},{GOO_SIGN,21,0},{ANCHOR_HOME,22,0},{CINEMA,24,0},{JAIL,27,0}
    };
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(day,&game.town,sites[i]));
    day->larry_met = 1;
    CHECK(day_build(day,&game.town,(Object){GYM,31,0}));
    CHECK(day_welcome_gene(day) && day_welcome_neptune(day) && passport_claim(day,PASSPORT_LAST,NULL));
    CHECK(city_sync_story(game.city,&game.town));
    for (int x = -1; x >= -2; --x)
        for (int y = 1; y <= 2; ++y) {
            CityQuote quote;
            CHECK(city_quote(game.city,(Cell){x,y},&quote) && city_purchase(game.city,quote));
        }
    for (int x = -18; x < 0; ++x)
        for (int y = 9; y < 27; ++y) {
            Cell c = {x,y};
            if (city_obstacle(game.city,c)) CHECK(city_clear(game.city,c,0));
        }
    day->outer_cleared = true;
    CHECK(city_house_buy(game.city,&game.town,(Cell){-17,10},0));
    CityId id = city_house_buy(game.city,&game.town,tower,0);
    CHECK(id && city_house_kind(id) == CIVILIAN_TOWER);
    city_houses_away(game.city,HOUSE_BUILD,false);
    CHECK(day_move(day,&game.town,day_lot_index(day,PINEAPPLE_LOT),(Cell){-9,17}));
    CHECK(story_layout_changed(&game,PINEAPPLE));
    save_and_reload();
    CHECK(city_occupied_homes(game.city) == 2 && art_sync_civilians(&art,game.city,false));
    send(6);
    if (game.panel == SNOW_PANEL) press(KEY_ESCAPE);
    live(134);
    Vector2 p = game.walkers[PLANKTON].position;
    CHECK(p.x == -11 && p.y == 21 && game.snowballs.throwers[PLANKTON].frame == 36);
    game.camera = (TownCamera){project(p.x,p.y),ZOOM_MAX};
    game.camera.center.y -= 40;
    return id;
}

static void city_clicks(FirstDay initial)
{
    enum { ROOF, BEHIND, GAP, FOLLOW, WALK, FAR };
    for (int test = ROOF; test <= FAR; ++test) {
        bool person = test >= FOLLOW;
        bool address = test != BEHIND && test != FAR;
        Cell tower = person ? (Cell){-17,14} : test == ROOF ? (Cell){-10,22} : (Cell){-13,19};
        CityId id = tower_street(initial,tower);
        Vector2 at = {640,test == GAP ? 364 : 280};
        if (person) {
            // Same overlap with and without Follow; also try one step in front.
            if (test == WALK) live(5);
            CityHome *h = &game.city->homes[1];
            h->phase = HOUSE_STROLL;
            h->cell = h->next = test == WALK ? (Cell){-11,21} : (Cell){-12,20};
            h->elapsed = test == WALK;
            h->rest = test == WALK ? 0 : 10;
            if (test == WALK) ++h->next.x;
            if (test == FOLLOW) game.house_follow = id;
            CHECK(city_houses_valid(game.city,&game.town));
            at.y = test == WALK ? 318 : 286;
        }
        int alpha = leap_alpha(at);
        CHECK(test == GAP ? alpha == 0 : alpha > 200);
        CHECK(pick_house(&game,&art,at,NULL) == (address ? id : 0));
        frame(at,UP);
        CHECK(game.house_hover == (address ? id : 0) && game.fish_hover == (address && person));
        // Keep the address highlight fixed while isolating the actor outline.
        int idle = leap_gold((Vector2){-1,-1});
        int hover = leap_gold(at);
        CHECK(address ? hover == idle : hover > idle+50);
        frame(at,PRESS);
        CHECK(game.pressed && game.house_press == (address ? id : 0));
        CHECK(address ? game.pressed_action.type == ACT_NONE :
              game.pressed_action.type == ACT_RESIDENT && game.pressed_action.value == PLANKTON);
        live(1);
        alpha = leap_alpha(at);
        CHECK(test == GAP ? alpha == 0 : alpha > 200);
        // Change the visible winner under a held press in both directions.
        if (test == BEHIND || test == FOLLOW) {
            if (test == BEHIND) live(23); // Plankton lands, revealing the tower.
            else game.house_follow = 0;
            pose_actors(&game,&art);
            frame(at,HOLD);
            CHECK(game.house_hover == (address ? 0 : id) && game.house_press == (address ? id : 0));
            if (address) CHECK(menus(&game,&art,false).type == ACT_RESIDENT);
        }
        frame(at,RELEASE);
        CHECK(address ? game.panel == HOUSE_PANEL && game.house_selected == id :
              game.panel == NO_PANEL && game.activity_open && game.focus_who == PLANKTON);
    }
    CHECK(art_sync_civilians(&art,NULL,false));
}

static void competition(const FirstDay *stages)
{
    FirstDay initial = stages[10];
    season_told(&initial);
    start_town(initial);
    CHECK(day_tuxedo_start(day) && !snow_task_start(day,snow_goal(day)->tasks[0]));
    save_and_reload();
    CHECK(!snow_can_send(&game,SQUIDWARD));
    start_town(initial);
    open_snow();
    send(0);
    CHECK(!day_tuxedo_start(day));
    day->tuxedo = (IndoorJob){WORK_READY,0};
    CHECK(!day_valid(day));
    day->tuxedo = (IndoorJob){0};
    send(2);
    send(4);
    send(6);
    choose(ACT_SNOW_PICK,KRABS);
    choose(ACT_SNOW_FIGHT,SANDY);
    CHECK(day->snow.fight_ticks == SNOW_FIGHT_TICKS && !season_task_start(day,season_goal(day)->tasks[0]-1));
    const int suits[] = {OUTFIT_SANTA,OUTFIT_TREE,OUTFIT_SQUIDWARD_SANTA};
    for (int i = 0; i < 3; ++i) {
        int who = outfit_defs[suits[i]].who;
        CHECK(outfit_earn(day,suits[i]) && outfit_wear(day,who,suits[i]));
        CHECK(snow_hand(day,who));
    }
    save_and_reload();
    live(560);
    for (int i = 0; i < 3; ++i) {
        int who = outfit_defs[suits[i]].who;
        CHECK(outfit_worn(day,who) == suits[i] && snow_job(day,who).phase == WORK_OUTSIDE);
    }
    for (int i = 0; i < 3; ++i) {
        game.camera.zoom = i == 0 ? ZOOM_MIN : i == 1 ? ZOOM_HOME : ZOOM_MAX;
        game.sky_ticks = (i == 1 ? 300 : 750)*SIM_HZ;
        shot(i == 0 ? "six-wide" : i == 1 ? "six" : "six-close");
    }
    game.local_date = 20270107;
    live(1);
    CHECK(!snow_open(day) && snow_pay_waiting(day));
    open_snow();
    int coins = day->kitchen.coins;
    choose(ACT_SNOW_CLAIM,KRABS);
    CHECK(day->kitchen.coins == coins+65 && snow_job(day,KRABS).phase == WORK_IDLE);
    save_and_reload();
    open_snow();
    choose(ACT_SNOW_CLAIM,SQUIDWARD);
    CHECK(day->kitchen.coins == coins+65+50 && !snow_hand(day,SQUIDWARD));
}

// Find the bottom of the red door in the actual front elevation. A comparison
// with building_door alone would also pass for a missing door at the lot origin.
static Vector2 bakery_sill(void)
{
    Image front = art.masks[BAKERY];
    CHECK(front.width == 450 && front.height == 480);
    int left = front.width, right = 0;
    for (int x = 270; x < 330; ++x) {
        Color c = GetImageColor(front,x,416);
        if (c.a > 200 && c.r > 160 && c.g < 80 && c.b < 80) {
            if (x < left) left = x;
            right = x;
        }
    }
    CHECK(right-left > 25);
    int x = (left+right)/2;
    for (int y = 416; y < front.height; ++y) {
        Color c = GetImageColor(front,x,y);
        if (c.r < 160) return (Vector2){x,y};
    }
    CHECK(false);
    return (Vector2){0};
}

static void check_bakery_feet(int facing, Vector2 sill, int progress)
{
    const Walker *w = &game.walkers[PATRICK];
    int index = day_lot_index(day,BAKERY_LOT);
    Rectangle box = object_box(&game,&art,game.town.objects[index],facing);
    Vector2 mark = cell_screen(game.camera,w->cell.x,w->cell.y);
    Vector2 feet = cell_screen(game.camera,w->position.x,w->position.y);
    float x = box.x+box.width*(facing ? 450-sill.x : sill.x)/450;
    float y = box.y+box.height*sill.y/480;
    float t = (float)progress/DOOR_TICKS;
    CHECK(fabsf(feet.x-(mark.x+t*(x-mark.x))) < 1);
    CHECK(fabsf(feet.y-(mark.y+t*(y-mark.y))) < 1);
}

static void bakery_visit(FirstDay initial)
{
    season_told(&initial);
    Vector2 sill = bakery_sill();
    for (int facing = 0; facing < 2; ++facing) {
        start_town(initial);
        int index = day_lot_index(day,BAKERY_LOT);
        Cell c = day->lots[BAKERY_LOT];
        CHECK(day_move_facing(day,&game.town,index,c,facing) && story_layout_changed(&game,BAKERY));
        game.camera = (TownCamera){project(c.x+1,c.y+1),ZOOM_MAX};
        CHECK(snow_goal(day)->quest == 3826);
        send(0);
        const Walker *w = &game.walkers[PATRICK];
        live(SNOW_TRAVEL-DOOR_TICKS);
        for (int i = 1; i <= DOOR_TICKS; ++i) {
            live(1);
            CHECK(w->phase == ENTER_HOUSE && w->doorway == i);
            check_bakery_feet(facing,sill,i);
        }
        CHECK(w->snow.inside && !resident_available(&game,PATRICK));
        CHECK(snow_hand(day,PATRICK)->ticks == 360*SIM_HZ);
        save_and_reload();
        check_bakery_feet(facing,sill,DOOR_TICKS);
        season_run(day,360*SIM_HZ);
        CHECK(snow_hand(day,PATRICK)->travel == SNOW_TRAVEL);
        for (int i = 1; i < DOOR_TICKS; ++i) {
            live(1);
            CHECK(w->phase == EXIT_HOUSE && w->doorway == i);
            check_bakery_feet(facing,sill,DOOR_TICKS-i);
        }
        live(SNOW_TRAVEL-DOOR_TICKS);
        CHECK(snow_hand(day,PATRICK)->travel == 1 && !snow_claim(day,PATRICK,NULL));
        live(1);
        CHECK(snow_claim(day,PATRICK,NULL) && !snow_claim(day,PATRICK,NULL));
    }
}

static void stored_visits(const FirstDay *stages)
{
    FirstDay initial = stages[16];
    season_told(&initial);
    start_town(initial);
    send(0);
    press(KEY_ESCAPE);
    live(SNOW_TRAVEL+1);
    CHECK(snow_job(day,SQUIDWARD).phase == WORK_INSIDE);
    season_run(day,snow_hand(day,SQUIDWARD)->ticks);
    send(1);
    press(KEY_ESCAPE);
    live(SNOW_TRAVEL+1);
    CHECK(snow_job(day,SQUIDWARD).phase == WORK_READY && snow_job(day,PLANKTON).phase == WORK_INSIDE);
    fort_menu();
    shot("rent");
    choose(ACT_FORT_STORE,0);
    CHECK(day->snow.fort == FORT_STORED && !snow_hand(day,PLANKTON));
    save_and_reload();
    open_snow();
    shot("stored");
    choose(ACT_SNOW_CLAIM,SQUIDWARD);
    CHECK(day->snow.done == 1 && !snow_hand(day,SQUIDWARD));
    choose(ACT_SNOW_PLACE,FORT_SQUIDWARD);
    press(KEY_ESCAPE);
    CHECK(game.panel == BUILD_PANEL && day->snow.fort == FORT_STORED);
    choose(ACT_SNOW_PLACE,FORT_SQUIDWARD);
    put((Cell){23,18},FORT_SQUIDWARD);
    send(1);
    CHECK(day->snow.done == 1 && snow_hand(day,PLANKTON)->travel == SNOW_TRAVEL);
}

static void introductions(const FirstDay *stages)
{
    FirstDay initial = stages[0];
    season_told(&initial);
    FirstDay absent = initial;
    absent.lots[CHUM_LOT] = (Cell){-1,-1};
    start_town(absent);
    live(TALK_PAUSE+1);
    CHECK(game.panel == NO_PANEL && !snow_open(day));
    editor_action(&game,(Action){ACT_SEASON,0});
    editor_action(&game,(Action){ACT_SNOW,0});
    CHECK(game.panel == SEASON_PANEL);
    start_town(initial);
    game.arrivals = 1;
    live(1);
    game.arrivals = 0;
    game.pending_talk = TALK_BAKERY;
    live(1);
    game.pending_talk = 0;
    season_live(&game,1,true);
    CHECK(game.panel == NO_PANEL);
    expect(TALK_SNOW);
    press(KEY_ENTER);
    CHECK(game.talk_index == 1 && !day->snow.step);
    save_and_reload();
    expect(TALK_SNOW);
    game.local_date = 20270107;
    live(1);
    press(KEY_ESCAPE);
    CHECK(game.panel == NO_PANEL && !day->snow.step && !snow_open(day));
    listen(TALK_WINTER_SHORT);
    CHECK(!snow_dialogue(day));
}

static Image notice_frame(void)
{
    BeginDrawing();
    ClearBackground(BLACK);
    menus(&game,&art,true);
    rlDrawRenderBatchActive();
    Image image = LoadImageFromScreen();
    EndDrawing();
    CHECK(image.width == VIEW_W && image.height == VIEW_H && image.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return image;
}

// Level 24 on the first of two ready throws. The banner may change the header,
// but the seven rows, any tree warning and the payout must look just as before.
static void level_claim(FirstDay initial)
{
    if (initial.snow.step == 14) {
        memset(initial.prizes,0,sizeof initial.prizes);
        while (prize_count(&initial,-1) < PRIZE_LIMIT) CHECK(prize_win(&initial,HOLIDAY_TREE));
        initial.snow.owed = 3;
    }
    initial.kitchen.xp = passport_xp(24)-11;
    season_told(&initial);
    start_town(initial);
    send(0);
    send(2);
    CHECK(snow_run(day,120*SIM_HZ+2*SNOW_TRAVEL));
    LevelProgress before = level_progress(day);
    choose(ACT_SNOW_CLAIM,SQUIDWARD);
    level_feedback(&game,before);
    CHECK(game.panel == SNOW_PANEL && game.level_ticks == 4*SIM_HZ && game.message_time > 0);
    CHECK(strstr(game.message,"Squidward") && strstr(game.message,"+2550 coins") && strstr(game.message,"+11 XP"));
    float time = game.message_time;
    game.message_time = 0;
    Image banner = notice_frame();
    game.message_time = time;
    Image both = notice_frame();
    game.level_ticks = 0;
    Image claim = notice_frame();
    game.level_ticks = 4*SIM_HZ;
    const Color *a = both.data, *b = claim.data, *c = banner.data;
    CHECK(!memcmp(a+106*VIEW_W,b+106*VIEW_W,(VIEW_H-106)*VIEW_W*sizeof(Color)));
    // Sample the left end of the banner and the middle of the confirmation.
    CHECK(memcmp(a+30*VIEW_W+240,b+30*VIEW_W+240,110*sizeof(Color)));
    CHECK(memcmp(a+680*VIEW_W+500,c+680*VIEW_W+500,280*sizeof(Color)));
    UnloadImage(banner);
    UnloadImage(claim);
    UnloadImage(both);
    choose(ACT_SNOW_CLAIM,SPONGEBOB);
    CHECK(game.panel == SNOW_PANEL && day->snow.done == 5 && strstr(game.message,"SpongeBob"));
    CHECK(day->kitchen.coins == initial.kitchen.coins+2600 && day->kitchen.xp == before.xp+22 &&
          day->jelly == initial.jelly+5 && day->snow.owed == initial.snow.owed);
}

static void boundaries(const FirstDay *stages)
{
    for (int i = 1; i <= SNOW_STEPS; ++i) {
        FirstDay initial = stages[i];
        season_told(&initial);
        start_town(initial);
        open_snow();
        const SnowGoal *goal = snow_goal(day);
        if (!goal->gift && i != 13) {
            send(0);
            open_snow();
        }
        game.local_date = 20270107;
        live(1);
        CHECK(day->season.closed && !snow_open(day) && game.panel == SNOW_PANEL);
        SnowWars before = day->snow;
        editor_action(&game,(Action){ACT_SNOW_START,goal->tasks[0]});
        CHECK(!memcmp(&before,&day->snow,sizeof before));
        press(KEY_ESCAPE);
        listen(TALK_WINTER_SHORT);
        listen(TALK_SNOW_FAREWELL);
        CHECK(!snow_dialogue(day) && !snow_open(day));
        save_and_reload();
        game.local_date = 20261224;
        live(1);
        CHECK(!snow_open(day));
        game.local_date = 20271224;
        listen(TALK_WINTER);
        press(KEY_ESCAPE);
        listen(TALK_SNOW+i-1);
        CHECK(day->snow.step == i && game.panel == SNOW_PANEL);
    }
    for (int i = 3; i <= 7; i += 4) {
        FirstDay initial = stages[i];
        season_told(&initial);
        while (prize_count(&initial,-1) < PRIZE_LIMIT) CHECK(prize_win(&initial,HOLIDAY_TREE));
        start_town(initial);
        jobs(i);
        listen(TALK_SNOW+i);
        CHECK(strstr(game.message,"still owed") && strstr(game.message,i == 3 ? "Pink Coral Tree" : "Silver Tree"));
        shot(i == 3 ? "owed-pink" : "owed-silver");
        CHECK(day->snow.step == i+2 && day->snow.owed == (i == 3 ? 1 : 2));
        listen(TALK_SNOW+i+1);
        shot(i == 3 ? "held-pink" : "held-silver");
    }
}

int snow_play(const FirstDay *stages, const char *folder, bool clip)
{
    output = folder;
    film = clip;
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Snow Wars controls");
    if (!IsWindowReady()) return 77;
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    through_story(stages);
    if (!film) {
        airborne_clicks(stages[10]);
        city_clicks(stages[10]);
        bakery_visit(stages[12]);
        competition(stages);
        stored_visits(stages);
        introductions(stages);
        level_claim(stages[10]);
        level_claim(stages[14]);
        boundaries(stages);
    }
    city_free(game.city);
    art_unload(&art);
    CloseWindow();
    puts("Snow Wars: live controls, calendar and City saves.");
    return 0;
}
