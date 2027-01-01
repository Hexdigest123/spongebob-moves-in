/* HEX-257, HEX-790. Read the actual Storage controls and the names and counts
 * drawn in a hidden window. Optional: --pictures DIR. No audio device. */
#include "core/city_internal.h"
#include "core/day_codec.h"
#include "core/level.h"
#include "core/prizes.h"
#include "editor.h"
#include "render/boardwalk.h"
#include "render/scenery.h"
#include "ui/widgets.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { UP, PRESS, HOLD, RELEASE };
static int mouse, held_key, scroll;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mouse == PRESS)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (mouse == PRESS || mouse == HOLD))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && mouse == RELEASE)
#define IsKeyPressed(k) ((k) == held_key)
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) ((k) == held_key)
#define GetMouseWheelMove() scroll
#include "platform/input.c"

// Keep the foreground passes of the labels, omitting outlines and shadows.
typedef struct { char text[128]; Rectangle box; Color color; } Label;
static Label labels[500];
static int written;
static void record(Font f, const char *s, Vector2 p, float size, float gap, Color color)
{
    if (ColorIsEqual(color,UI_CREAM) || ColorIsEqual(color,UI_HONEY) || ColorIsEqual(color,UI_AQUA)) {
        CHECK(written < 500);
        Label *l = &labels[written++];
        snprintf(l->text,sizeof l->text,"%s",s);
        l->box = (Rectangle){p.x,p.y,MeasureTextEx(f,s,size,gap).x,size};
        l->color = color;
    }
    DrawTextEx(f,s,p,size,gap,color);
}
#define DrawTextEx record
#include "ui/widgets.c"
#undef DrawTextEx

static Game game;
static FirstDay *const day = &game.day;
static Art art;
static Viewport view;
static const char *pictures;
static const char path[] = "pending-prizes-test.slot";
static const SeasonDef *const winter = &season_defs[SEASON_WINTER];

static void frame(int x, int y, int button)
{
    game.pointer = viewport_pointer(view,(Vector2){floorf(x*view.scale),floorf(y*view.scale)});
    mouse = button;
    editor_update(&game,&art,1.f/60);
    mouse = UP;
}

static void press(int k)
{
    held_key = k;
    editor_update(&game,&art,1.f/60);
    held_key = 0;
}

static void click(int x, int y, ActionType type, int value)
{
    frame(x,y,UP);
    Action a = menus(&game,&art,false);
    CHECK(a.type == type && (value < 0 || a.value == value));
    for (int i = PRESS; i <= RELEASE; ++i) frame(x,y,i);
}

static void shelf(void)
{
    CHECK(game.panel == NO_PANEL && game.tool == BROWSE);
    click(1180,624,ACT_BUILD,0);
    click(962,148,ACT_BUILD_PAGE,2);
    click(1020,650,ACT_BUILD_PAGE,STORAGE_PAGE);
    CHECK(game.build_page == STORAGE_PAGE && game.panel == BUILD_PANEL && !game.storage_page);
}

static void screen(const char *name)
{
    written = 0;
    if (pictures) pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    BeginMode2D((Camera2D){.zoom=view.scale});
    if (pictures) {
        draw_landscape(&game,&art);
        draw_boardwalk(&game,boardwalk_state(&game),&art);
        draw_scenery(&game,&art);
        draw_town(&game,&art);
    }
    menus(&game,&art,true);
    EndMode2D();
    if (pictures && name) {
        Image image = LoadImageFromScreen();
        CHECK(ExportImage(image,TextFormat("%s/%d-%s-%s.png",pictures,image.width,game.city ? "city" : "town",name)));
        UnloadImage(image);
    }
    EndDrawing();
}

static int label_index(const char *s)
{
    for (int i = written-1; i >= 0; --i) if (!strcmp(labels[i].text,s)) return i;
    return -1;
}

enum { CAPACITY = 131072 };
static size_t read_slot(unsigned char *bytes)
{
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t n = fread(bytes,1,CAPACITY,f);
    CHECK(n && feof(f) && !ferror(f) && !fclose(f));
    return n;
}

static void check_slot(const unsigned char *before, size_t n)
{
    static unsigned char after[CAPACITY];
    static FirstDay copy;
    City *loaded = NULL;
    CHECK(read_slot(after) == n && !memcmp(before,after,n));
    CHECK(game.city ? city_slot_update(game.city,path) : day_save(day,path));
    CHECK(read_slot(after) == n && !memcmp(before,after,n));
    CHECK(city_slot_preview(&copy,path,NULL,NULL) == STORY_SAVED && owed_prizes(&copy) == owed_prizes(day));
    CHECK(city_slot_load(&loaded,path,11) && city_attach(loaded,&copy));
    CHECK(!memcmp(copy.prizes,day->prizes,sizeof copy.prizes));
    CHECK(!memcmp(copy.season.owed,day->season.owed,sizeof copy.season.owed));
    CHECK(!memcmp(&copy.snow,&day->snow,sizeof copy.snow));
    CHECK(city_slot_update(loaded,path) && read_slot(after) == n && !memcmp(before,after,n));
    city_free(loaded);
    CHECK(!remove(path));
}

static void rebuild(void)
{
    CHECK(day_town(day,&game.town));
    story_neighbors(&game);
    CHECK(!game.city || city_validate_layout(game.city,&game.town));
    game.dirty = false;
}

// The ordinary Town and a City with signed land and access to Projects.
static void found(bool city)
{
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    game.sky_ticks = 300*SIM_HZ;
    game.walk_seed = 1357;
    story_camera(&game.camera);
    day_init(day);
    day->sectors = 0xffff;
    day->kitchen.coins = 100000;
    day->kitchen.xp = passport_xp(PASSPORT_LAST);
    day->lots[PINEAPPLE_LOT] = (Cell){11,22};
    day->harvests = 63;
    day->lots[DAVE_LOT] = (Cell){20,21};
    day->wishes[DAVE].served = 1;
    day->lots[BAKERY_LOT] = (Cell){20,9};
    CHECK(day_clear(day,(Cell){26,9},0));
    const Object sites[] = {
        {JAIL,9,9},{MOAI,10,1},{ROCK_HOME,15,1},{NET_STORE,12,5},{GOO_SIGN,16,4},
        {CINEMA,23,17},{JUDY_HOME,0,0},{HARRY_HOME,2,0},{TREEDOME,18,0},
        {POLICE_STATION,25,0},{ANCHOR_HOME,28,0},{BOATING_SCHOOL,0,9},
        {PUFF_HOME,0,16},{MUSEUM,0,20},{CHUM_BUCKET,0,29}
    };
    CHECK(day_town(day,&game.town));
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(day,&game.town,sites[i]));
    day->larry_met = 1;
    CHECK(day_build(day,&game.town,(Object){GYM,0,25}) && day_welcome_gene(day) && day_welcome_neptune(day));
    CHECK(passport_claim(day,PASSPORT_LAST,NULL));
    if (city) {
        game.city = city_import(day,11);
        CHECK(game.city && city_attach(game.city,day));
        CityQuote q;
        CHECK(city_quote(game.city,(Cell){-1,1},&q) && city_purchase(game.city,q));
        for (int x = -4; x <= -3; ++x)
            for (int y = 13; y <= 14; ++y)
                if (city_obstacle(game.city,(Cell){x,y})) {
                    CHECK(city_clear(game.city,(Cell){x,y},0));
                    day->outer_cleared = true;
                }
    }
    game.local_date = 20261201;
    CHECK(season_date(day,game.local_date) == SEASON_STARTED);
    rebuild();
}

static void track(int count)
{
    Season *s = &day->season;
    s->goal = 10;
    s->told = s->placed = 1;
    s->x = 19;
    s->y = 22;
    s->loading = 600*SIM_HZ;
    s->count = count;
    rebuild();
}

static void date(int today, SeasonChange change)
{
    game.local_date = today;
    CHECK(season_date(day,today) == change);
    rebuild();
}

static void check_list(unsigned total)
{
    int start = label_index(TextFormat("Owed prizes (%u)",total));
    CHECK(start >= 0 && label_index("Back to storage") > start);
    int owned = prize_count(day,-1), stored = prizes_stored(day,-1);
    CHECK(label_index(TextFormat("Lifetime prize limit: %d / 256     (%d stored + %d placed)",owned,stored,owned-stored)) > start);
    if (owned == PRIZE_LIMIT) CHECK(label_index("Putting a prize away won't free a slot. These gifts can't be collected.") > start);
    else CHECK(label_index("Putting a prize away keeps its slot. Only prizes count toward this limit.") > start);
    for (int i = start; i < written; ++i) {
        Rectangle b = labels[i].box;
        CHECK(b.height >= 23 && b.x >= 120 && b.x+b.width <= 1160 && b.y > 0 && b.y+b.height < VIEW_H);
        for (int j = start; j < i; ++j) CHECK(!CheckCollisionRecs(b,labels[j].box));
    }
    int names = 0;
    for (int i = 0; i < 16; ++i) {
        int kind = i < 14 ? winter->rewards[i].kind : i == 14 ? PINK_CORAL_TREE : SILVER_TREE;
        unsigned copies = i < 14 ? day->season.owed[SEASON_WINTER][i] : (day->snow.owed >> (i-14)) & 1u;
        int line = label_index(catalog[kind].name);
        CHECK((line > start) == (copies != 0));
        if (!copies) continue;
        ++names;
        CHECK(line+1 < written && !strcmp(labels[line+1].text,TextFormat("x %u",copies)));
        CHECK(ColorIsEqual(labels[line].color,UI_CREAM) && ColorIsEqual(labels[line+1].color,UI_HONEY));
        Rectangle b = labels[line].box;
        CHECK(b.x+b.width < labels[line+1].box.x && fabsf(b.y-labels[line+1].box.y) < 5);
        click((int)b.x-36,(int)b.y+12,ACT_BLOCK,0);
        click((int)b.x+8,(int)b.y+12,ACT_BLOCK,0);
        click((int)labels[line+1].box.x+8,(int)b.y+12,ACT_BLOCK,0);
    }
    int trees = !!(day->snow.owed & 1)+!!(day->snow.owed & 2);
    CHECK((label_index("Past winters") > start) == (names > trees));
    CHECK((label_index("Snow Wars") > start) == (trees > 0));
    CHECK(written-start == 4+2*names+(names > trees)+(trees > 0));
}

// Inspecting the list must leave even a blocked wallet and the City slot intact.
static void read_list(unsigned total, const char *picture)
{
    static unsigned char before[CAPACITY];
    int page = game.storage_page;
    CHECK(day_valid(day) && owed_prizes(day) == total);
    CHECK(game.city ? city_slot_save(game.city,path) : day_save(day,path));
    size_t n = read_slot(before);
    game.dirty = false;
    bool cards = storage_cards(&game) != 0;
    int x = cards ? 790 : 640, y = cards ? 212 : 500;
    screen(NULL);
    int button = label_index(TextFormat("Owed prizes (%u)",total));
    CHECK(button >= 0);
    Rectangle b = labels[button].box;
    CHECK(b.height >= 20 && b.x > (cards ? 658 : 451) && b.x+b.width < (cards ? 932 : 829));
    CHECK(label_index(TextFormat("Storage (%d)",(int)decoration_count(&game))) >= 0);
    click(x,y,ACT_OWED_PRIZES,0);
    CHECK(game.panel == OWED_PANEL);
    TownCamera camera = game.camera;
    screen(picture);
    check_list(total);
    click(30,380,ACT_BLOCK,0);
    scroll = 1;
    frame(300,360,PRESS);
    frame(550,420,HOLD);
    frame(550,420,RELEASE);
    scroll = -1;
    frame(300,360,UP);
    scroll = 0;
    press(KEY_LEFT);
    press(KEY_ENTER);
    press(KEY_F);
    press(KEY_R);
    CHECK(game.panel == OWED_PANEL && game.tool == BROWSE && !game.over_world && !game.restore_lot);
    CHECK(!memcmp(&camera,&game.camera,sizeof camera));
    int back = (int)labels[label_index("Back to storage")].box.y+10;
    int close_y = (int)labels[label_index(TextFormat("Owed prizes (%u)",total))].box.y+30;
    frame(640,back,PRESS);
    frame(300,360,RELEASE);
    CHECK(game.panel == OWED_PANEL);
    frame(300,360,PRESS);
    mouse = HOLD;
    press(KEY_ESCAPE);
    frame(300,360,RELEASE); // A card can be under the pointer again.
    CHECK(game.panel == BUILD_PANEL && game.storage_page == page);
    click(x,y,ACT_OWED_PRIZES,0);
    click(640,back,ACT_CLOSE,0);
    CHECK(game.panel == BUILD_PANEL && game.storage_page == page);
    click(x,y,ACT_OWED_PRIZES,0);
    click(1176,close_y,ACT_CLOSE,0);
    CHECK(game.panel == BUILD_PANEL && game.build_page == STORAGE_PAGE && game.storage_page == page);
    CHECK(!game.dirty && game.tool == BROWSE && !game.restore_lot);
    check_slot(before,n);
}

static void place(int x, int y)
{
    game.camera = (TownCamera){project(x,y),ZOOM_HOME};
    for (int i = 0; i < 25; ++i) {
        Vector2 p = cell_screen(game.camera,x+i%5-2,y+i/5-2);
        frame((int)p.x,(int)p.y,UP);
        if (!game.over_world || game.preview.x != x || game.preview.y != y) continue;
        frame((int)p.x,(int)p.y,PRESS);
        frame((int)p.x,(int)p.y,RELEASE);
        CHECK(game.pinned && preview_result(&game) == PLACE_OK);
        press(KEY_ENTER);
        CHECK(game.panel == NO_PANEL && game.tool == BROWSE);
        return;
    }
    CHECK(false);
}

static void last_slot(bool city)
{
    found(city);
    shelf();
    screen("empty");
    CHECK(label_index("Storage is empty") >= 0 && !owed_prizes(day));
    press(KEY_ESCAPE);
    track(1080);
    for (int i = 0; i < 255; ++i) CHECK(prize_win(day,HOLIDAY_TREE));
    click(1224,148,ACT_SEASON,0);
    click(1062,560,ACT_SEASON_REWARD,12);
    CHECK(prize_code(day->prizes[255].kind) == 130 && season_claimed(day,12));
    for (int i = 0; i < 14; ++i) if (i != 12)
        click(142+(int)(i*76.6f),560,ACT_SEASON_REWARD,i);
    CHECK(day->season.claimed == (1<<12) && !owed_prizes(day));
    screen("failed-claim");
    click(1060,509,ACT_SEASON_STORAGE,0);
    screen("active");
    CHECK(label_index("Decoration storage") >= 0 && label_index("Storage (256)") >= 0);
    click(810,340,ACT_RESTORE_DECOR,PRIZE_OFFER+255);
    press(KEY_F);
    place(city ? -4 : 22,city ? 13 : 24);
    CHECK(day->prizes[255].facing == 1 && day->prizes[255].placed);
    if (city) CHECK(city_at(game.city,(Cell){-4,13}) == 4095);
    date(20270107,SEASON_ENDED);
    CHECK(day->season.claimed == 0x3fff && !day->season.owed[SEASON_WINTER][12]);
    CHECK(!prize_win(day,HOLIDAY_TREE) && owed_prizes(day) == 13);
    shelf();
    screen("one-placed");
    read_list(13,"globe");
    press(KEY_ESCAPE);
    for (int i = 0, slot = 0; slot < 255; ++i) {
        Object o = {HOLIDAY_TREE,i%TOWN_SIZE,i/TOWN_SIZE};
        CHECK(i < TOWN_SIZE*TOWN_SIZE);
        if (day_check(day,&game.town,o,-1) == PLACE_OK) CHECK(prize_place(day,&game.town,slot++,o,0));
    }
    rebuild();
    CHECK(!storage_cards(&game) && !decoration_count(&game) && prizes_placed(day) == 256);
    shelf();
    screen("all-placed");
    CHECK(label_index("No decorations in storage") >= 0 && label_index("Storage (0)") >= 0);
    read_list(13,"january");
    press(KEY_ESCAPE);
    CHECK(prize_store(day,&game.town,255));
    date(20270601,SEASON_SAME);
    shelf();
    read_list(13,"june");
    click(640,350,ACT_RESTORE_DECOR,PRIZE_OFFER+255);
    CHECK(game.preview_flipped == 1);
    press(KEY_ESCAPE);
    press(KEY_ESCAPE);
    date(20271201,SEASON_STARTED);
    track(1079);
    click(1224,148,ACT_SEASON,0);
    click(142,560,ACT_SEASON_REWARD,0);
    CHECK(season_can_claim(day,0) && !season_can_claim(day,13) && !day->season.claimed);
    click(1060,509,ACT_SEASON_STORAGE,0);
    read_list(13,"december");
    // At midnight the running track freezes. The balance changes only after
    // leaving the list and the underlying shelf.
    click(790,212,ACT_OWED_PRIZES,0);
    frame(300,360,PRESS);
    game.local_date = 20280107;
    season_live(&game,1,false);
    frame(300,360,RELEASE);
    CHECK(day->season.closed && !day->season.over && game.panel == OWED_PANEL && owed_prizes(day) == 13);
    press(KEY_ESCAPE);
    season_live(&game,1,false);
    CHECK(game.panel == BUILD_PANEL && !day->season.over);
    press(KEY_ESCAPE);
    season_live(&game,1,false);
    CHECK(day->season.over);
    CHECK(day->season.owed[SEASON_WINTER][0] == 2 && day->season.owed[SEASON_WINTER][13] == 1);
    shelf();
    read_list(26,"two-winters");
    press(KEY_ESCAPE);
}

static void mixed(bool city)
{
    found(city);
    track(1080);
    if (city) {
        for (int i = 0; i < FESTIVAL_HOMES; ++i) {
            CHECK(city_house_buy(game.city,&game.town,(Cell){3+3*(i%10),33-5*(i/10)},0));
            city_houses_away(game.city,HOUSE_BUILD,false);
        }
        city_wishes_init(game.city);
        for (int i = 0; i < FESTIVAL_HOMES; ++i) {
            CivilianWish *wish = &game.city->homes[i].wish;
            wish->served = 10;
            wish->offer = 11;
            wish->previous = wish->food;
        }
    }
    CHECK(day_build(day,&game.town,(Object){WANTED_POSTER,20,18}) && day_store_decor(day,&game.town,POSTER_LOT));
    for (int i = 0; i < PRIZE_LIMIT; ++i) {
        int kind = winter->rewards[(i*5+2)%14].kind;
        CHECK(prize_win(day,kind));
        day->prizes[i].facing = (i+i/14+1)%2;
    }
    shelf();
    screen("ordinary");
    CHECK(label_index("Decoration storage    1 / 3") >= 0);
    press(KEY_ESCAPE);
    day->snow.step = 4;
    CHECK(snow_told(day,3806) && day->snow.owed == 1);
    rebuild();
    shelf();
    read_list(1,"pink");
    CHECK(label_index("Nutty Plankton") < 0);
    press(KEY_ESCAPE);
    day->snow.step = 8;
    CHECK(snow_told(day,3814) && day->snow.owed == 3);
    day->snow.step = 15;
    CHECK(snow_told(day,3832) && day->snow.fort == FORT_STORED);
    day->kitchen.coins = INT_MAX;
    day->season.loaded = 1;
    CHECK(season_task_start(day,winter->goals[10].tasks[0]-1));
    date(20270107,SEASON_ENDED);
    CHECK(day->season.owed[SEASON_WINTER][SEASON_LOAD] && season_task(day,SQUIDWARD));
    if (city) {
        for (int i = 0; i < 3; ++i) CHECK(city_pennant_award(game.city));
        CHECK(festival_valid(game.city));
    }
    CHECK(storage_cards(&game) == (city ? 19u : 16u) && decoration_count(&game) == (city ? 261u : 258u));
    shelf();
    frame(30,380,UP);
    screen("shelf");
    CHECK(label_index(city ? "Storage (261)" : "Storage (258)") >= 0);
    frame(790,212,UP);
    screen("hover");
    frame(790,212,PRESS);
    screen("press");
    frame(980,360,RELEASE);
    CHECK(game.panel == BUILD_PANEL);
    frame(980,360,PRESS);
    frame(790,212,HOLD);
    frame(790,212,RELEASE);
    CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
    read_list(16,"all");
    click(300,360,ACT_RESTORE_DECOR,POSTER_LOT);
    press(KEY_ESCAPE);
    click(980,360,ACT_RESTORE_DECOR,PRIZE_OFFER);
    CHECK(game.preview.kind == CANDY_ARCH && game.preview_flipped == 1);
    press(KEY_ESCAPE);
    click(1040,212,ACT_STORAGE_PAGE,1);
    click(1040,212,ACT_STORAGE_PAGE,2);
    read_list(16,NULL);
    click(300,360,ACT_RESTORE_DECOR,PRIZE_OFFER+10);
    CHECK(game.preview_flipped == 1);
    press(KEY_ESCAPE);
    CHECK(game.storage_page == 2);
    click(220,212,ACT_STORAGE_PAGE,1);
    click(220,212,ACT_STORAGE_PAGE,0);
    click(640,360,ACT_SNOW_PLACE,FORT_SQUIDWARD);
    CHECK(game.preview.kind == FORT_SQUIDWARD);
    place(22,24);
    CHECK(day->snow.fort == FORT_PLACED && day->snow.rent == FORT_RENT_TICKS && owed_prizes(day) == 16);
    if (city) {
        press(KEY_B);
        click(422,76,ACT_CITY,0);
        click(1030,130,ACT_CITY_TAB,CITY_PROJECTS);
        click(1030,620,ACT_FESTIVAL_STORAGE,-1);
        CHECK(game.storage_page == 2 && stored_pennants(&game) == 3);
        screen("pennants");
        read_list(16,NULL);
        click(980,520,ACT_PENNANT_RESTORE,3);
        press(KEY_ESCAPE);
        CHECK(game.storage_page == 2);
        click(980,520,ACT_PENNANT_RESTORE,3);
        place(24,22);
        CHECK(city_pennant(game.city,2)->placed && stored_pennants(&game) == 2);
    }
    date(20271201,SEASON_STARTED);
    uint32_t *due = day->season.owed[SEASON_WINTER];
    CHECK(due[SEASON_LOAD] == 1 && due[SEASON_TASK_PAY+winter->goals[10].tasks[0]-1] == 1);
    shelf();
    read_list(16,"pay");
    press(KEY_ESCAPE);
    // Largest accepted closed-winter counts, including the last window.
    track(1080);
    date(20280107,SEASON_ENDED);
    day->season.opened = 99991201;
    for (int i = 0; i < 14; ++i) due[i] = 9999-1970+1;
    due[SEASON_GOAL_PAY+3] = 1;
    shelf();
    screen("maximum-shelf");
    read_list(14*8030+2,"maximum");
    press(KEY_ESCAPE);
}

static void hidden(bool city)
{
    found(city);
    track(1079);
    day->snow.step = 8;
    CHECK(prize_win(day,PINK_CORAL_TREE));
    while (prize_count(day,-1) < 255) CHECK(prize_win(day,HOLIDAY_TREE));
    CHECK(season_claim(day,0) && snow_told(day,3814) && day->snow.owed == 2);
    date(20270107,SEASON_ENDED);
    CHECK(!day->season.owed[SEASON_WINTER][0] && !day->season.owed[SEASON_WINTER][13]);
    shelf();
    read_list(13,"silver");
    CHECK(label_index("Nutty Plankton") < 0 && label_index("Festive Coral") < 0 && label_index("Pink Coral Tree") < 0);
    press(KEY_ESCAPE);

    found(city);
    day->season.owed[SEASON_WINTER][SEASON_TASK_PAY] = 1;
    day->season.owed[SEASON_WINTER][SEASON_LOAD] = 8;
    day->season.owed[SEASON_WINTER][SEASON_GOAL_PAY+3] = 1;
    CHECK(day_valid(day) && !owed_prizes(day));
    shelf();
    screen("only-pay");
    CHECK(label_index("Storage is empty") >= 0);
    click(640,500,ACT_BLOCK,0);
    editor_action(&game,(Action){ACT_OWED_PRIZES,0});
    CHECK(game.panel == BUILD_PANEL);
    // A valid carried balance before the calendar's next delivery attempt.
    day->season.owed[SEASON_WINTER][0] = 2;
    read_list(2,"carried");
    press(KEY_ESCAPE);

    // Both tree gifts were delivered. At the limit all fourteen holiday
    // gifts are still owed, including kinds already in the town's inventory.
    found(city);
    track(1080);
    day->snow.step = 4;
    CHECK(snow_told(day,3806));
    CHECK(prize_place(day,&game.town,0,(Object){PINK_CORAL_TREE,22,24},1));
    day->snow.step = 8;
    CHECK(snow_told(day,3814) && !day->snow.owed);
    CHECK(prize_code(day->prizes[0].kind) == 20112 && prize_code(day->prizes[1].kind) == 20101);
    while (prize_count(day,-1) < PRIZE_LIMIT) CHECK(prize_win(day,HOLIDAY_TREE));
    date(20270107,SEASON_ENDED);
    shelf();
    read_list(14,"winter");
    CHECK(label_index("Snow Wars") < 0);
    press(KEY_ESCAPE);
}

// As in snow_test's full_winter, carry the final load, Santa Suit job and
// two Fort deliveries straight into December with no room for payment.
static void blocked_pay(bool city)
{
    found(city);
    track(119);
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(day,HOLIDAY_TREE));
    day->snow.step = 4;
    CHECK(snow_told(day,3806));
    day->snow.step = 8;
    CHECK(snow_told(day,3814));
    day->snow.step = 15;
    CHECK(snow_told(day,3832) && snow_fort_place(day,&game.town,(Object){FORT_SQUIDWARD,22,24},0));
    day->snow.step = 17;
    CHECK(snow_told(day,3836));
    CHECK(snow_task_start(day,snow_goal(day)->tasks[0]));
    CHECK(snow_run(day,60*SIM_HZ+2*SNOW_TRAVEL));
    CHECK(snow_task_start(day,snow_goal(day)->tasks[1]));
    day->season.goal = 14;
    day->season.loaded = 1;
    int suit = season_goal(day)->tasks[0]-1;
    CHECK(season_task_start(day,suit));
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    day->kitchen.coins = INT_MAX;
    date(20271201,SEASON_ENDED);
    CHECK(day->season.count == 120);
    date(20271201,SEASON_STARTED);
    const uint32_t *due = day->season.owed[SEASON_WINTER];
    CHECK(day->snow.owed == 3 && due[0] && due[1] && due[SEASON_LOAD] && due[SEASON_TASK_PAY+suit]);
    shelf();
    read_list(4,"four-gifts");
    press(KEY_ESCAPE);
    day->kitchen.coins = coins;
    date(20271201,SEASON_SAME);
    CHECK(snow_claim(day,PATRICK,NULL) && snow_claim(day,SPONGEBOB,NULL));
    date(20271201,SEASON_SAME);
    CHECK(day->kitchen.coins == coins+131 && day->kitchen.xp == xp+56 && owed_prizes(day) == 4);
}

int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1],"--pictures")) pictures = argv[2];
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Owed prizes");
    if (!IsWindowReady()) return 77;
    CHECK(art_load(&art));
    CHECK(winter->reward_count == 14 && PRIZE_LIMIT == 256);
    for (int i = 0; i < 14; ++i) CHECK(prize_code(winter->rewards[i].kind) == 118+i);
    CHECK(!FileExists(path));
    for (int w = 1280; w >= 640; w /= 2) {
        for (int i = 0; i < 200 && (GetRenderWidth() != w || GetRenderHeight() != w*9/16); ++i) {
            SetWindowSize(w,w*9/16);
            BeginDrawing();
            EndDrawing();
            WaitTime(.01);
        }
        CHECK(GetRenderWidth() == w && GetRenderHeight() == w*9/16);
        view = viewport_fit(w,w*9/16);
        for (int city = 0; city <= 1; ++city) {
            last_slot(city);
            mixed(city);
            hidden(city);
            blocked_pay(city);
            printf("%dx%d %s: winter, trees, pay, storage and identical saves passed\n",w,w*9/16,city ? "City" : "Town");
        }
    }
    city_free(game.city);
    art_unload(&art);
    CloseWindow();
    return EXIT_SUCCESS;
}
