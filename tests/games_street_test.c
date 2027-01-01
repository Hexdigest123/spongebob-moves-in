/* HEX-309. The review camera and the staged layouts are test-only.
 * The credits, rankings, walkers, cast, scenery and lights are the game's. */
#include "editor.h"
#include "dialogue.h"
#include "render/games_street.h"
#include "render/outfit_art.h"
#include "render/sports.h"
#include "core/city_clear.h"
#include "core/games.h"
#include "core/elapsed.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)
#include "games_town.h"

static Game g;
static Art art;
static FirstDay base, opened;
static const int diners[] = {SPONGEBOB,PATRICK,LARRY};
enum { DAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ, START = 20270523, FIRST = 20270619, END = 20270624 };

static void setup(void)
{
    Town town;
    before_tower(&base);
    CHECK(day_town(&base,&town) && day_build(&base,&town,(Object){TOWER_HOME,12,33}));
    games_full_town(&base);
    CHECK(season_date(&base,START) == SEASON_STARTED && season_scene_done(&base,TALK_GAMES_STORE));
    opened = base;
    CHECK(day_town(&opened,&town));
    for (int y = 0; y < TOWN_SIZE && !opened.season.placed; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object shop = {FULL_OF_HEALTH,x,y};
            if (day_check_facing(&opened,&town,shop,-1,0) != PLACE_OK) continue;
            CHECK(season_place(&opened,&town,shop));
            break;
        }
    CHECK(season_scene_done(&opened,TALK_GAMES_CANS) && day_valid(&opened));
}

static void put(int kind, int x, int y)
{
    CHECK(town_place_facing(&g.town,footprints,(Object){kind,x,y},-1,0));
}

static void start(int who, int x, int y)
{
    Walker *w = &g.walkers[who];
    g.neighbors[who] = w->cell = (Cell){x,y};
    w->position = (Vector2){x,y};
}

static void stage(void)
{
    game_init(&g);
    g.mode = STORY;
    g.sky_ticks = DAY;
    g.bubbles = false;
    g.walk_seed = 431;
    g.local_date = START;
    g.day = opened;
    // Keep the valid roster and shelf, with a staged street for the camera.
    g.town = (Town){0};
    for (int i = 0; i < RESIDENT_COUNT; ++i) g.neighbors[i] = (Cell){1+i,1};
    const int cast[] = {KRABS,SPONGEBOB,PATRICK,LARRY,SQUILLIAM};
    for (int i = 0; i < 5; ++i) {
        int who = cast[i];
        g.neighbors[who] = (Cell){4+4*i,5};
    }
    walk_reset(&g);
    for (int i = 0; i < RESIDENT_COUNT; ++i) g.walkers[i].rest = 900;
    g.gary.visible = false;
    CHECK(games_cans(&g.day) == CAN_LIMIT);
    put(FULL_OF_HEALTH,14,14);
    g.camera = (TownCamera){project(16,14),ZOOM_MAX};
}

static void serve(int who, int can)
{
    SeasonPay paid;
    CHECK(games_eat(&g.day,who,can,g.local_date,&paid));
    CHECK(paid.count == can_defs[can].knobs);
    CHECK(!g.games_street[who].phase);
    CHECK(games_street_meal(&g,who,can));
}

static void wear(int outfit)
{
    CHECK(outfit_owned(&g.day,outfit) || outfit_earn(&g.day,outfit));
    CHECK(outfit_wear(&g.day,outfit_defs[outfit].who,outfit));
}

static void table(int a, int b, int c)
{
    stage();
    put(KARATE_DOJO,8,15);
    put(SPIN_CLASS,14,7);
    put(STREET_LIGHT,13,17);
    put(STREET_LIGHT,16,11);
    put(BENCH,14,18);
    put(HAMMOCK,19,10);
    put(CORAL,20,13);
    put(CORAL,13,14);
    for (int i = 5; i <= 30; ++i) {
        town_path(&g.town,footprints,(Cell){17,i},true);
        town_path(&g.town,footprints,(Cell){i,17},true);
    }
    start(a,17,20);
    start(b,17,10);
    start(c,23,17);
    serve(a,CAN_BREAD);
    serve(b,CAN_MILK);
    serve(c,CAN_FLAKES);
}

static void lunch(void)
{
    table(SPONGEBOB,PATRICK,LARRY);
}

static void dressed_lunch(bool second)
{
    if (second) {
        table(PATRICK,SPONGEBOB,SQUIDWARD);
        wear(OUTFIT_MARTIAN);
        wear(OUTFIT_ANCHOR);
        wear(OUTFIT_SQUIDWARD_SANTA);
    } else {
        table(KRABS,SQUIDWARD,PATRICK);
        wear(OUTFIT_NAVY);
        wear(OUTFIT_TUXEDO);
        wear(OUTFIT_TREE);
    }
    start(LARRY,5,1);
}

static void turn(int round)
{
    g.local_date = FIRST+round-1;
    CHECK(season_date(&g.day,g.local_date) == SEASON_SAME);
    CHECK(g.day.games.round == round);
}

static void results(int round)
{
    turn(1);
    CHECK(games_eat(&g.day,SPONGEBOB,CAN_FLAKES,g.local_date,NULL));
    CHECK(games_eat(&g.day,LARRY,CAN_BREAD,g.local_date,NULL));
    CHECK(games_eat(&g.day,PATRICK,CAN_MILK,g.local_date,NULL));
    if (round > 1) turn(round);
    CHECK(games_valid(&g.day));
}

static void arena(bool final)
{
    stage();
    g.town = (Town){0};
    put(FULL_OF_HEALTH,24,10);
    put(COLISEUM,12,11);
    if (final) put(GILDED_TORCH,14,18);
    put(STREET_LIGHT,7,17);
    put(STREET_LIGHT,20,15);
    put(DANCE_STUDIO,6,14);
    put(SPIN_CLASS,18,11);
    put(CORAL,8,13);
    put(CORAL,17,13);
    for (int i = 4; i <= 30; ++i) {
        town_path(&g.town,footprints,(Cell){i,18},true);
        town_path(&g.town,footprints,(Cell){16,i},true);
    }
    for (int i = 16; i <= 21; ++i) town_path(&g.town,footprints,(Cell){18,i},true);
    g.sky_ticks = final ? NIGHT : DAY;
    g.camera = (TownCamera){project(13,16),final ? ZOOM_MAX : ZOOM_MAX-1};
    results(final ? GAMES_OVER : 2);
    if (final) CHECK(games_winner(&g.day) == SPONGEBOB);
    start(SPONGEBOB,18,final ? 21 : 15);
    start(SQUILLIAM,18,final ? 15 : 21);
    start(LARRY,12,21);
    start(PATRICK,8,18);
    start(KRABS,22,18);
    CHECK(games_street_gather(&g) == 4);
    CHECK(games_street_gather(&g) == 0);
}

static void dressed_final(void)
{
    arena(true);
    wear(OUTFIT_ANCHOR);
    wear(OUTFIT_TREE);
    wear(OUTFIT_NAVY);
}

static void step(void)
{
    ++g.clock.ticks;
    mood_step(&g,1);
    animate_steps(&g,1);
}

static void advance(int count)
{
    while (count-- > 0) step();
}

static void together(bool fast)
{
    lunch();
    g.fast = fast;
    Games credited = g.day.games;
    int coins = g.day.kitchen.coins, xp = g.day.kitchen.xp;
    CHECK(!games_eat(&g.day,SPONGEBOB,CAN_BREAD,g.local_date,NULL));
    CHECK(!games_street_meal(&g,SQUILLIAM,CAN_MILK));
    CHECK(!games_street_meal(&g,SPONGEBOB,-1));
    CHECK(!games_street_gather(&g));
    int dining = 0, cheering = 0, departed = 0;
    Cell stops[3] = {0};
    for (int t = 0; t < 340; ++t) {
        Vector2 before[3];
        for (int i = 0; i < 3; ++i) before[i] = g.walkers[diners[i]].position;
        if (t == 100) {
            GamesVisit hold = g.games_street[SPONGEBOB];
            g.panel = PAUSE_PANEL;
            animate_steps(&g,0);
            walk_step(&g,8);
            CHECK(!memcmp(&hold,&g.games_street[SPONGEBOB],sizeof hold));
            g.panel = NO_PANEL;
        }
        step();
        day_production_step(&g.day,1,fast);
        season_run(&g.day,1);
        int bites = 0, cheers = 0;
        for (int i = 0; i < 3; ++i) {
            int who = diners[i];
            const Walker *w = &g.walkers[who];
            CHECK(town_inside(w->cell) && town_at(&g.town,footprints,w->cell) < 0);
            CHECK(hypotf(w->position.x-before[i].x,w->position.y-before[i].y) < .1f);
            CHECK(!reacting(&g,who) && meal_target(&g,who));
            if (games_biting(&g,who)) {
                ++bites;
                stops[i] = w->cell;
                CHECK(!w->elapsed && !resident_foreground(&g,who));
                CHECK(abs(w->cell.x-17)+abs(w->cell.y-15) <= 5);
            }
            if (games_cheer_frame(&g,who) >= 0) ++cheers;
            if (!g.games_street[who].phase && w->elapsed) departed |= 1<<i;
        }
        dining += bites == 3;
        cheering += cheers == 3;
    }
    CHECK(dining >= MEAL_TICKS && cheering >= 40 && departed == 7);
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < i; ++j)
            CHECK(abs(stops[i].x-stops[i].y-stops[j].x+stops[j].y) >= 3 ||
                  abs(stops[i].x+stops[i].y-stops[j].x-stops[j].y) >= 6);
    CHECK(g.day.kitchen.coins == coins && g.day.kitchen.xp == xp);
    CHECK(g.day.games.eaten == credited.eaten && g.day.games.filling == credited.filling-340);
    CHECK(g.day.games.eaters[LARRY].full == credited.eaters[LARRY].full-340);
    CHECK(games_valid(&g.day));
}

static void interrupted(void)
{
    // An existing stride finishes smoothly, even when the resident is
    // invited and then called to work before the landing.
    stage();
    start(SPONGEBOB,17,21);
    Walker *w = &g.walkers[SPONGEBOB];
    w->duration = 20;
    w->rest = 0;
    w->remaining = 1;
    w->route[0] = (Cell){17,20};
    advance(8);
    CHECK(w->elapsed == 8);
    serve(SPONGEBOB,CAN_MILK);
    advance(4);
    CHECK(w->elapsed == 12 && fabsf(w->position.y-20.4f) < .001f);
    CHECK(day_work_start(&g.day,SPONGEBOB));
    advance(8);
    CHECK(!g.games_street[SPONGEBOB].phase && w->cell.y == 20 && !w->elapsed);
    CHECK(day_job(&g.day,SPONGEBOB).phase == WORK_GOING && g.day.games.eaten == 1);

    lunch();
    advance(10);
    CHECK(g.walkers[LARRY].elapsed);
    g.day.work[LARRY] = (IndoorJob){WORK_READY,0};
    g.day.visits[PATRICK] = -1;
    step();
    CHECK(!g.games_street[LARRY].phase && !g.games_street[PATRICK].phase);
    CHECK(g.day.work[LARRY].phase == WORK_READY && g.day.visits[PATRICK] != 0);
    CHECK(season_date(&g.day,END) == SEASON_ENDED);
    step();
    CHECK(!g.games_street[SPONGEBOB].phase && !games_street_gather(&g));
    CHECK(g.day.games.eaten == 3);

    lunch();
    advance(100);
    CHECK(games_biting(&g,SPONGEBOB));
    CHECK(day_timed_wish(&g.day,SPONGEBOB));
    day_wish_step(&g.day,1);
    CHECK(g.day.wish_age[SPONGEBOB] == 1);
    int food = g.day.wishes[SPONGEBOB].food;
    g.drag_food = food;
    g.day.kitchen.stock[food] = 1;
    story_drop(&g,SPONGEBOB);
    CHECK(!games_biting(&g,SPONGEBOB) && g.meals[SPONGEBOB].left == MEAL_TICKS);
    step();
    CHECK(!g.games_street[SPONGEBOB].phase && g.day.games.eaten == 3);
    CHECK(g.meals[SPONGEBOB].left == MEAL_TICKS-1 && !g.day.kitchen.stock[food]);

    lunch();
    advance(100);
    Cell feet = g.walkers[SPONGEBOB].cell;
    GroundFind *chest = &g.day.finds.item[FIND_CHEST];
    chest->tile = 1+feet.x+TOWN_SIZE*feet.y;
    step();
    CHECK(!g.games_street[SPONGEBOB].phase && day_find_at(&g.day,feet) == FIND_CHEST);
    CHECK(g.day.games.eaten == 3);

    lunch();
    advance(12);
    g.town.objects[0].x = 28;
    walk_layout_changed(&g,FULL_OF_HEALTH);
    step();
    CHECK(!g.games_street[LARRY].phase && g.day.games.eaten == 3);
    walk_reset(&g);
    CHECK(!g.games_street[PATRICK].phase);
    lunch();
    advance(90);
    game_init(&g);
    CHECK(!g.games_street[SPONGEBOB].phase);
}

static void blocked(void)
{
    stage();
    start(SPONGEBOB,3,19);
    for (int y = 0; y < TOWN_SIZE; ++y) put(GILDED_TORCH,10,y);
    serve(SPONGEBOB,CAN_FLAKES);
    advance(27);
    CHECK(games_biting(&g,SPONGEBOB) && g.walkers[SPONGEBOB].cell.x == 3);
    CHECK(g.day.games.eaten == 1);
    stage();
    g.meals[PATRICK].left = MEAL_TICKS;
    CHECK(games_eat(&g.day,PATRICK,CAN_MILK,g.local_date,NULL));
    CHECK(!games_street_meal(&g,PATRICK,CAN_MILK));
    CHECK(g.meals[PATRICK].left == MEAL_TICKS);
    start(LARRY,17,17);
    g.walkers[LARRY].phase = RETURN_HOME;
    g.walkers[LARRY].remaining = 1;
    g.walkers[LARRY].route[0] = (Cell){17,16};
    g.walkers[LARRY].duration = 20;
    start(SPONGEBOB,19,18);
    serve(SPONGEBOB,CAN_BREAD);
    Cell mark = g.games_street[SPONGEBOB].mark;
    CHECK(mark.x != 17 || (mark.y != 17 && mark.y != 16));
    CHECK(g.walkers[LARRY].remaining == 1 && g.walkers[LARRY].route[0].y == 16);
    // A route assigned after the diners sit down has priority, too.
    lunch();
    advance(100);
    start(KRABS,17,21);
    Walker *w = &g.walkers[KRABS];
    w->phase = RETURN_HOME;
    w->remaining = 4;
    for (int i = 0; i < 4; ++i) w->route[i] = (Cell){17,17+i};
    step();
    CHECK(!g.games_street[SPONGEBOB].phase && w->remaining == 4 && w->route[0].y == 17);
    CHECK(games_biting(&g,LARRY) && games_biting(&g,PATRICK));

    stage();
    g.town = (Town){0};
    put(FULL_OF_HEALTH,TOWN_SIZE-3,TOWN_SIZE-3);
    start(PATRICK,TOWN_SIZE-10,TOWN_SIZE-3);
    serve(PATRICK,CAN_BREAD);
    CHECK(town_inside(g.games_street[PATRICK].mark));
    advance(10);
    CHECK(games_biting(&g,PATRICK));
}

static void competition(void)
{
    for (int round = 1; round <= GAMES_DAYS; ++round) {
        stage();
        g.town.flipped[0] = 1;
        start(LARRY,15,20);
        start(SPONGEBOB,12,19);
        start(SQUILLIAM,20,20);
        results(round);
        CHECK(games_street_gather(&g) > 0);
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            if (!g.games_street[i].phase) continue;
            CHECK(i == SQUILLIAM || games_racing(&g.day,i));
            CHECK(g.games_street[i].venue.kind == FULL_OF_HEALTH);
            CHECK(g.games_street[i].mark.y >= 17);
        }
        turn(round+1);
        step();
        CHECK(!g.games_street[SPONGEBOB].phase);
    }
    stage();
    turn(GAMES_OVER);
    CHECK(!games_street_gather(&g));
    arena(false);
    advance(160);
    CHECK(games_judging(&g));
    for (int i = 0; i < 3; ++i) CHECK(games_at_gate(&g,diners[i]));
    arena(true);
    advance(160);
    CHECK(games_judging(&g));
    g.day.visits[SPONGEBOB] = -1;
    step();
    for (int i = 0; i < RESIDENT_COUNT; ++i) CHECK(!g.games_street[i].phase);

    arena(true);
    Games score = g.day.games;
    int calls = 0, cheers = 0;
    for (int t = 0; t < 440; ++t) {
        step();
        calls += games_judging(&g);
        if (games_cheer_frame(&g,SPONGEBOB) >= 0) ++cheers;
    }
    CHECK(calls == GAMES_CALL && cheers == 2*CELEBRATION_TICKS);
    CHECK(!memcmp(&score,&g.day.games,sizeof score));
    for (int i = 0; i < RESIDENT_COUNT; ++i) CHECK(!g.games_street[i].phase);
}

static void outside(void)
{
    game_init(&g);
    g.mode = STORY;
    g.local_date = START;
    g.day = base;
    g.city = city_import(&g.day,37);
    CHECK(g.city && city_attach(g.city,&g.day));
    CityQuote quote;
    CHECK(city_quote(g.city,(Cell){-1,1},&quote) && city_purchase(g.city,quote));
    for (int y = 9; y < 18; ++y)
        for (int x = -9; x < 0; ++x) {
            Cell c = {x,y};
            if (!city_obstacle(g.city,c)) continue;
            CHECK(city_clear(g.city,c,0));
            g.day.outer_cleared = true;
        }
    CHECK(street_layout(&g) && day_town(&g.day,&g.town));
    Object shop = {FULL_OF_HEALTH,-8,10};
    CHECK(city_check_story(g.city,&g.town,shop,-1,0) == PLACE_OK);
    CHECK(season_place(&g.day,&g.town,shop) && city_sync_story(g.city,&g.town));
    CHECK(season_scene_done(&g.day,TALK_GAMES_CANS));
    story_neighbors(&g);
    start(KRABS,-5,13);
    serve(KRABS,CAN_BREAD);
    for (int t = 0; t < 180 && !games_biting(&g,KRABS); ++t) step();
    CHECK(games_biting(&g,KRABS) && g.walkers[KRABS].cell.x < 0 && city_owned(g.city,g.walkers[KRABS].cell));
    city_free(g.city);
    g.city = NULL;
}

static Image picture(void)
{
    Viewport v = viewport_fit(GetRenderWidth(),GetRenderHeight());
    pose_actors(&g,&art);
    pose_sports(&g,&art);
    BeginDrawing();
    ClearBackground(BLACK);
    Vector2 center = {VIEW_W*.5f,VIEW_H*.5f};
    BeginMode2D((Camera2D){.offset={v.width*.5f,v.height*.5f},.target=center,.zoom=v.scale});
    draw_landscape(&g,&art);
    draw_scenery(&g,&art);
    draw_town(&g,&art);
    EndMode2D();
    Image out = LoadImageFromScreen();
    EndDrawing();
    CHECK(out.width == v.width && out.height == v.height && out.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return out;
}

static int differences(Image a, Image b)
{
    CHECK(a.width == b.width && a.height == b.height);
    int n = 0;
    const Color *p = a.data, *q = b.data;
    for (int i = 0; i < a.width*a.height; ++i)
        n += abs(p[i].r-q[i].r)+abs(p[i].g-q[i].g)+abs(p[i].b-q[i].b) > 18;
    return n;
}

// Read just the posed cast cell. A can drawn later over the street cannot pass.
static Image figure(RenderTexture2D target, const Game *game, int who)
{
    pose_actors(game,&art);
    BeginTextureMode(target);
    ClearBackground(BLACK);
    draw_actor(&art,who,(Rectangle){110,90,100,160},game->walkers[who].left,WHITE);
    EndTextureMode();
    Image out = LoadImageFromTexture(target.texture);
    CHECK(out.data && out.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return out;
}

static void costume_checks(void)
{
    static Game ordinary;
    RenderTexture2D target = LoadRenderTexture(320,320);
    CHECK(target.id);
    for (int outfit = 0; outfit < OUTFIT_COUNT; ++outfit) {
        int who = outfit_defs[outfit].who;
        stage();
        wear(outfit);
        start(who,17,17);
        serve(who,CAN_BREAD);
        Games paid = g.day.games;
        advance(23);
        CHECK(games_biting(&g,who) && games_bite_frame(&g,who) == 6);
        ordinary = g;
        games_street_clear(&ordinary);
        ordinary.meals[who] = (Meal){.food=BURGER,.left=MEAL_TICKS-6};
        for (int left = 0; left < 2; ++left) {
            g.walkers[who].left = ordinary.walkers[who].left = left;
            Image plain = figure(target,&ordinary,who);
            Dress dress = resident_dress(&art,&g,who);
            CHECK(dress.outfit == outfit && (dress.meal != NULL) == (who != SPONGEBOB));
            Vector2 *lip = who == SPONGEBOB ? &art.cast->sponge_mouth : &art.cast->dressed_mouth[who];
            Vector2 expected = *lip;
            CHECK(expected.y < -.2f);
            Image cans[CAN_COUNT];
            for (int can = 0; can < CAN_COUNT; ++can) {
                *lip = (Vector2){0};
                g.games_street[who].can = can+1;
                cans[can] = figure(target,&g,who);
                CHECK(lip->x == expected.x && lip->y == expected.y);
                CHECK(differences(plain,cans[can]) > 120);
                for (int i = 0; i < can; ++i) CHECK(differences(cans[i],cans[can]) > 120);
            }
            g.games_street[who].can = CAN_BREAD+1;
            for (int i = 0; i < CAN_COUNT; ++i) UnloadImage(cans[i]);
            UnloadImage(plain);
        }
        // Once swallowed, the dressed eating clip alone should remain.
        advance(40);
        CHECK(games_bite_frame(&g,who) == 25);
        ordinary.meals[who].left = MEAL_TICKS-25;
        Image a = figure(target,&g,who), b = figure(target,&ordinary,who);
        CHECK(!differences(a,b));
        UnloadImage(a);
        UnloadImage(b);
        advance(50);
        CHECK(games_cheer_frame(&g,who) == 25 && !reacting(&g,who));
        // Compare the cartwheel (including the star), wand, money and clarinet
        // with their usual performances at the same frame.
        ordinary.meals[who] = (Meal){0};
        if (who == SQUIDWARD) ordinary.clarinet_left = CLARINET_TICKS-25;
        else ordinary.celebration_left[who] = CELEBRATION_TICKS-25;
        a = figure(target,&g,who);
        b = figure(target,&ordinary,who);
        CHECK(!differences(a,b));
        UnloadImage(a);
        UnloadImage(b);
        CHECK(!memcmp(&paid,&g.day.games,sizeof paid) && outfit_worn(&g.day,who) == outfit);
    }
    UnloadRenderTexture(target);
    dressed_final();
    advance(274);
    CHECK(games_winner(&g.day) == SPONGEBOB && games_cheer_frame(&g,SPONGEBOB) >= 0);
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (i != SPONGEBOB) CHECK(games_cheer_frame(&g,i) < 0);
    Image winner = picture();
    CHECK(resident_dress(&art,&g,SPONGEBOB).outfit == OUTFIT_ANCHOR);
    CHECK(outfit_wear(&g.day,SPONGEBOB,-1));
    Image regular = picture();
    CHECK(differences(winner,regular) > 500);
    UnloadImage(winner);
    UnloadImage(regular);
}

static void render_checks(void)
{
    for (int w = 1280; w >= 640; w /= 2) {
        for (int n = 0; n < 100 && GetRenderWidth() != w; ++n) {
            SetWindowSize(w,w*9/16);
            BeginDrawing();
            EndDrawing();
        }
        CHECK(GetRenderWidth() == w && GetRenderHeight() == w*9/16);
        for (int i = 0; i < 3; ++i) {
            lunch();
            g.camera.zoom = i == 0 ? ZOOM_MIN : i == 1 ? ZOOM_HOME : ZOOM_MAX;
            advance(100);
            Image a = picture();
            Image b = picture();
            CHECK(!differences(a,b));
            UnloadImage(b);
            for (int k = 0; k < 3; ++k) {
                GamesVisit *guest = &g.games_street[diners[k]];
                int can = guest->can;
                guest->can = can%CAN_COUNT+1;
                b = picture();
                CHECK(differences(a,b) > 12);
                UnloadImage(b);
                guest->can = can;
            }
            g.sky_ticks = NIGHT;
            b = picture();
            CHECK(differences(a,b) > w);
            UnloadImage(a);
            UnloadImage(b);
        }
        // A nearer lot hides the can along with its owner, even at night.
        stage();
        start(SPONGEBOB,17,17);
        serve(SPONGEBOB,CAN_MILK);
        advance(25);
        put(DANCE_STUDIO,18,18);
        g.sky_ticks = NIGHT;
        CHECK(games_biting(&g,SPONGEBOB));
        Image front = picture();
        g.games_street[SPONGEBOB].can = CAN_BREAD+1;
        Image behind = picture();
        CHECK(!differences(front,behind));
        UnloadImage(front);
        UnloadImage(behind);
        arena(true);
        advance(190);
        Image lit = picture();
        g.town.objects[2].x = 31;
        Image dark = picture();
        CHECK(differences(lit,dark) > w);
        UnloadImage(lit);
        UnloadImage(dark);

        // Hold the winner between cheers. Vary only the light on the
        // resident: the flame, ground spill and idle pose stay the same.
        arena(true);
        advance(235);
        GamesVisit *winner = &g.games_street[SPONGEBOB];
        CHECK(games_at_gate(&g,SPONGEBOB) && games_cheer_frame(&g,SPONGEBOB) < 0);
        memset(g.town.paths,0,sizeof g.town.paths);
        int visible = 0;
        for (int covered = 0; covered < 2; ++covered) {
            if (covered) put(DANCE_STUDIO,winner->mark.x+1,winner->mark.y+1);
            winner->phase = GAMES_SETTLING;
            winner->ticks = GAMES_SETTLE;
            lit = picture();
            winner->ticks = 0;
            dark = picture();
            int changed = differences(lit,dark);
            // Only the top of his head still shows above the studio roof.
            if (covered) CHECK(changed > w/5 && changed < visible/3);
            else {
                CHECK(changed > w/2);
                visible = changed;
            }
            UnloadImage(lit);
            UnloadImage(dark);
        }
    }
}

static void review(const char *folder, bool clip)
{
    static const struct { int from, frames, still; const char *name; } shots[] = {
        {0,0,98,"01-full-of-health"}, {0,0,195,"02-qualifiers"},
        {47,169,98,"03-costumes"}, {47,169,98,"04-costumes"},
        {131,175,202,"05-torch"}, {0,0,274,"06-winner"}
    };
    int frame = 0;
    for (size_t scene = 0; scene < sizeof shots/sizeof *shots; ++scene) {
        if (clip && !shots[scene].frames) continue;
        if (!scene) lunch();
        else if (scene == 1) arena(false);
        else if (scene < 4) dressed_lunch(scene == 3);
        else dressed_final();
        advance(clip ? shots[scene].from : shots[scene].still);
        for (int t = 0; t < (clip ? shots[scene].frames : 1); ++t) {
            Image a = picture();
            const char *path = clip ? TextFormat("%s/%04d.png",folder,frame++) :
                                      TextFormat("%s/%s.png",folder,shots[scene].name);
            CHECK(ExportImage(a,path));
            UnloadImage(a);
            step();
        }
    }
}

static void cast_check(void)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (i == SQUILLIAM) continue;
        stage();
        start(i,17,17);
        g.camera.center = project(15.75f,15.75f);
        serve(i,CAN_BREAD);
        advance(23);
        CHECK(games_biting(&g,i));
        g.walkers[i].left = i%2;
        Image a = picture();
        g.games_street[i].can = CAN_FLAKES+1;
        Image b = picture();
        CHECK(differences(a,b) > 32);
        UnloadImage(a);
        UnloadImage(b);
        advance(90);
        CHECK(games_cheer_frame(&g,i) >= 0);
        UnloadImage(picture());
        advance(30);
        CHECK(!g.games_street[i].phase && !reacting(&g,i));
    }
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    setup();
    if (argc == 1) {
        together(false);
        together(true);
        interrupted();
        blocked();
        competition();
        outside();
    }
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Games street");
    if (!IsWindowReady()) return 77;
    CHECK(IsWindowHidden() && art_load(&art));
    if (argc == 1) {
        costume_checks();
        cast_check();
        render_checks();
    }
    else if (argc == 3 && !strcmp(argv[1],"--pictures")) review(argv[2],false);
    else if (argc == 3 && !strcmp(argv[1],"--clip")) review(argv[2],true);
    else CHECK(false);
    art_unload(&art);
    CloseWindow();
    return EXIT_SUCCESS;
}
