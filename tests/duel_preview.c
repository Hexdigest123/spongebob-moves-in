/* HEX-324: review-only look at the clarinet duel in front of Squilliam's Tower.
 *
 *   duel-preview OUTPUT_FOLDER          the review pictures
 *   duel-preview --film OUT|-           20 s of raw RGBA frames, the show shortened
 *   duel-preview --film OUT|- full      the show at its own speed
 *   duel-preview --cells OUT TICK ...   both players, enlarged from the cast sheet
 *   duel-preview --at OUT TICK ZOOM day|night
 *   duel-preview --play OUTPUT_FOLDER   the duel in a Story town, from its panel to the prize
 *   duel-preview --wardrobe FOLDER      the same street at both zoom limits, and the HUD
 *
 * Built by hand (EXCLUDE_FROM_ALL): not a CTest, not part of the game and never
 * installed. Hidden window, no audio device, no save files. The show itself is
 * the game's own code; this program only sets the stage and turns the clock.
 * The town of --play is built and played by the rules, through the game's own buttons. */
#include "editor.h"
#include "core/city_internal.h"
#include "core/housing.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "core/quests.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "render/homes.h"
#include "render/lighting.h"
#include "render/scenery.h"

#include <limits.h>
#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { MORNING = 130*SIM_HZ, MIDDAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

static Game game;
static Art art;

/* ---- the town ------------------------------------------------------------- */

// The Tower's first cell. His door opens to the right, onto the main crossing.
enum { TX = 16, TY = 17 };
static const Cell mark[DUEL_PLAYERS] = {{TX+1,TY+3},{TX+3,TY+1}};

static void lot(int id, int x, int y, int facing)
{
    FirstDay *d = &game.day;
    d->lots[id] = (Cell){x,y};
    if (facing & 1) d->lot_flips |= UINT64_C(1) << id;
    if (facing & 2) d->lot_backs |= UINT64_C(1) << id;
}

static void pave(int x0, int y0, int x1, int y1)
{
    static Town plain;
    static FirstDay fresh;
    static bool ready;
    if (!ready) {
        day_init(&fresh);
        CHECK(day_town(&fresh,&plain));
        ready = true;
    }
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            if (plain.paths[y][x]) continue; // Paving is stored as a change.
            int bit = y*TOWN_SIZE+x;
            game.day.paving[bit/8] |= (unsigned char)(1u << bit%8);
        }
}

static void light(int kind, int x, int y, bool flip)
{
    int n = day_lights(&game.day);
    CHECK(n < LIGHT_LIMIT);
    game.day.lights[n] = (Object){kind,x,y};
    if (flip) game.day.light_flips |= UINT32_C(1) << n;
}

// Pull up the wild plants, as a player would before building.
static void clear_land(int x0, int y0, int x1, int y1)
{
    CHECK(x0 >= 0 && y0 >= 0 && x1 < TOWN_SIZE && y1 < TOWN_SIZE);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            int bit = 2*(y*TOWN_SIZE+x);
            game.day.cleared[bit/8] |= (unsigned char)(3u << bit%8);
        }
}

static void street(void)
{
    if (game.city) city_free(game.city);
    game_init(&game);
    day_init(&game.day);
    game.mode = STORY;
    game.walk_seed = 1357;
    game.bubbles = false;
    game.pointer = (Vector2){-1e4f,-1e4f};
    FirstDay *d = &game.day;
    d->sectors = 0xffff;
    d->kitchen.xp = passport_xp(JAIL_LEVEL);

    // The streets of a new town cross at (18,19). Keep them, widen the corner
    // in front of the Tower into a small square, and move the shops apart.
    d->opening[0] = (Cell){3,16}; // Krusty Krab, turned towards the street.
    d->opening_flips |= 1;
    d->opening[1] = (Cell){13,8};
    d->opening[2] = (Cell){20,10};
    d->opening[3] = (Cell){24,11};
    d->opening[4] = (Cell){24,12};
    d->opening[5] = (Cell){24,13};
    lot(PINEAPPLE_LOT,12,17,1);
    pave(3,19,9,19);
    pave(18,25,18,31);
    pave(17,20,17,20);
    pave(19,18,19,18);
    pave(17,19,19,20);
    lot(PATRICK_LOT,9,17,1);
    lot(SQUIDWARD_LOT,16,13,0);
    lot(SQUILLIAM_LOT,TX,TY,0);
    lot(DAVE_LOT,16,27,0);
    lot(JUDY_LOT,26,17,1);
    lot(SANDY_LOT,27,3,0);
    light(STREET_LIGHT,15,20,false);
    light(STREET_LIGHT,19,16,true);
    clear_land(8,8,25,27);
    CHECK(day_town(d,&game.town));
    static FirstDay staged, empty;
    staged = *d;
    day_init(&empty);
    empty.sectors = 0xffff;
    game.city = city_import(&empty,11);
    CHECK(game.city && city_attach(game.city,d));
    *d = staged;
    story_neighbors(&game);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        game.walkers[i].position = (Vector2){200,200}; // Off stage until placed.
        game.walkers[i].cell = (Cell){200,200};
        game.gait[i] = (Gait){0};
    }
    game.gary.visible = false;
    CHECK(art_sync_civilians(&art,game.city,false));
}

/* ---- the people ----------------------------------------------------------- */

// Seconds per tile and walk frames per tile, as in render/walk.c and actors.c.
static const struct { int who; float seconds, frames; } gaits[] = {
    {SQUIDWARD,.83f,22}, {SQUILLIAM,.5f,10.2f}, {SPONGEBOB,.66f,26},
    {PATRICK,.96f,29}, {SANDY,.69f,24}, {DAVE,.78f,23}
};

// Walk along one street from a to b, starting at a tick, then stand and look
// at the middle. Before and after, the legs ease into and out of the stride.
static void stroll(int who, Vector2 a, Vector2 b, float start, float t, bool left)
{
    CHECK(day_present(&game.day,who));
    size_t k = 0;
    while (gaits[k].who != who) CHECK(++k < sizeof gaits/sizeof *gaits);
    float dx = b.x-a.x, dy = b.y-a.y, length = hypotf(dx,dy), pace = gaits[k].seconds*SIM_HZ;
    float gone = length ? fmaxf(0,fminf(length,(t-start)/pace)) : 0, end = start+length*pace;
    bool walking = t > start && t < end;
    Walker *w = &game.walkers[who];
    w->position = length ? (Vector2){a.x+dx*gone/length,a.y+dy*gone/length} : a;
    w->cell = (Cell){(int)roundf(w->position.x),(int)roundf(w->position.y)};
    w->left = walking ? dx-dy < 0 : left;
    w->uphill = dx+dy < 0;
    w->phase = STROLL;
    float weight = t >= end ? 1-.16f*(t-end) : .22f*(t-start);
    game.gait[who] = (Gait){.distance=gone*gaits[k].frames,.weight=length ? fmaxf(0,fminf(1,weight)) : 0};
}

typedef struct { int who; Vector2 from, spot, to; float comes, goes; Face mood; } Watcher;
// They come along the two streets, keep the mood they have, and walk on.
static const Watcher watchers[] = {
    {SPONGEBOB,{25.5f,19},{22,19},{15,19},-60,4,FACE_HAPPY},
    {SANDY,{18,28},{18,23},{18,28},8,10,FACE_CURIOUS},
    {PATRICK,{28,19},{24,19},{28,19},40,-4,FACE_HAPPY},
    {DAVE,{18,30.5f},{18,25},{18,30.5f},86,-2,FACE_NORMAL}
};

static void audience(float t, float end)
{
    for (size_t i = 0; i < sizeof watchers/sizeof *watchers; ++i) {
        const Watcher *w = &watchers[i];
        bool left = w->spot.x-w->spot.y > mark[0].x-mark[0].y+2;
        game.moods[w->who] = (Mood){.face=w->mood};
        if (t < end+w->goes) stroll(w->who,w->from,w->spot,w->comes,t,left);
        else stroll(w->who,w->spot,w->to,end+w->goes,t,left);
    }
}

/* ---- the show ------------------------------------------------------------- */

static void clock_at(float tick)
{
    CHECK(tick >= 0);
    game.clock.ticks = 3000+(unsigned long long)tick;
    game.clock.remainder = tick-(int)tick;
}

static void play(const DuelPlan *plan, float tick)
{
    game.duel = (Duel){.plan=plan,.tick=(int)tick,.rival=SQUILLIAM};
    clock_at(tick);
    stroll(SQUIDWARD,(Vector2){mark[0].x,mark[0].y},(Vector2){mark[0].x,mark[0].y},0,0,false);
    stroll(SQUILLIAM,(Vector2){mark[1].x,mark[1].y},(Vector2){mark[1].x,mark[1].y},0,0,true);
}

// The same with everybody already watching, for the still pictures.
static void still(const DuelPlan *plan, float tick)
{
    play(plan,tick);
    audience(1e4f,1e6f);
    game.clock.ticks = 60; // Nobody on stage is halfway through a blink.
}

static Image shoot(Vector2 at, int zoom, int sky)
{
    game.camera = (TownCamera){project(at.x,at.y),zoom};
    game.sky_ticks = sky;
    viewport_fit(VIEW_W,VIEW_H);
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    BeginMode2D((Camera2D){.zoom=1});
    draw_landscape(&game,&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    EndMode2D();
    rlDrawRenderBatchActive();
    Image image = LoadImageFromScreen();
    EndDrawing();
    CHECK(image.width == VIEW_W && image.height == VIEW_H);
    return image;
}

static void keep(Image image, const char *path)
{
    CHECK(ExportImage(image,path));
    printf("%s\n",path);
    UnloadImage(image);
}

static const Color PAPER = {245,238,220,255}, INK = {20,48,66,255};

static void caption(Image *sheet, const char *text, float x, float y, float size, Color ink)
{
    Vector2 w = MeasureTextEx(art.body,text,size,0);
    ImageDrawTextEx(sheet,art.body,text,(Vector2){x-w.x*.5f,y},size,0,ink);
}

/* ---- the pictures --------------------------------------------------------- */

// Found by its beat, so that no picture depends on the plan's numbers.
static float moment(const DuelPlan *plan, DuelBeat beat, int round, float share)
{
    for (int t = 0; t < duel_length(plan); ++t) {
        DuelMoment m = duel_moment(plan,t);
        if (m.beat == beat && m.round == round) return t+share*m.length;
    }
    CHECK(!"no such beat");
    return 0;
}

// At 200% the frame holds the highest note and the last watcher's shoes.
static const Vector2 close_up = {TX+.05f,TY+.05f}, whole_square = {TX+1,TY+1};
static const Cell prize_spot = {20,21}; // Just off the crossing.

static void rounds(const char *path)
{
    static const struct { DuelBeat beat; int round; float share; const char *text; } step[] = {
        {DUEL_FIRST,0,.62f,"1  Squidward opens, stiff and a little off"},
        {DUEL_ANSWER,0,.74f,"2  Squilliam answers with ease, one brow up"},
        {DUEL_BOW,1,.46f,"3  ... and bows"},
        {DUEL_FIRST,2,.80f,"4  Round three: Squidward loses his balance"},
        {DUEL_ANSWER,3,.93f,"5  Round four: three notes at a time"},
        {DUEL_TOGETHER,3,.86f,"6  Both at once, Squidward gets carried away"},
        {DUEL_NOTE,3,.80f,"7  His one clean note. Squilliam is speechless"},
        {DUEL_THANKS,3,.62f,"8  For once, Squidward takes the bow"}
    };
    enum { W = 640, H = 600, TOP = 34, N = sizeof step/sizeof *step, COLUMNS = 4 };
    Image sheet = GenImageColor(COLUMNS*W+COLUMNS-1,2*(H+TOP),PAPER);
    street();
    for (int i = 0; i < N; ++i) {
        still(&duel_show,moment(&duel_show,step[i].beat,step[i].round,step[i].share));
        Image shot = shoot(close_up,ZOOM_MAX,MIDDAY);
        float x = i%COLUMNS*(W+1), y = i/COLUMNS*(H+TOP);
        ImageDrawImageRec(&sheet,shot,(Rectangle){(VIEW_W-W)/2.f-11,48,W,H},(Vector2){x,y+TOP},WHITE);
        UnloadImage(shot);
        caption(&sheet,step[i].text,x+W/2.f,y+6,22,INK);
    }
    keep(sheet,path);
}

// The finale as it looks in play, and the clean note close up.
static void after_dark(const char *path)
{
    enum { TOP = 34 };
    Image sheet = GenImageColor(VIEW_W,2*(VIEW_H+TOP),PAPER);
    street();
    for (int i = 0; i < 2; ++i) {
        still(&duel_show,i ? moment(&duel_show,DUEL_NOTE,3,.80f) : moment(&duel_show,DUEL_TOGETHER,3,.58f));
        Image shot = i ? shoot(close_up,ZOOM_MAX,NIGHT) : shoot(whole_square,ZOOM_HOME,NIGHT);
        ImageDrawImage(&sheet,shot,0,i*(VIEW_H+TOP)+TOP,WHITE);
        UnloadImage(shot);
        caption(&sheet,i ? "The clean note at 200%" : "The finale at 100%",VIEW_W/2.f,i*(VIEW_H+TOP)+6,22,INK);
    }
    keep(sheet,path);
}

static void prizes(const char *path)
{
    static const struct { const char *file, *name, *facts; } card[] = {
        {"ChumPhonograph","1  Record Player (favorite)","20622, 1 x 1 cell, 60 jelly in the supplied game"},
        {"SingingClams","2  Singing Clams","20304, 2 x 1 cells, 500 coins in the supplied game"},
        {"FancyPainting","3  Fancy Painting","20618, 1 x 2 cells, 45 jelly in the supplied game"}
    };
    enum { W = 640, H = 420, TOP = 34, CARD = 470, WIDE = 2*W+1, THIRD = WIDE/3 };
    Image sheet = GenImageColor(WIDE,CARD+2*(H+TOP),PAPER);
    for (int i = 0; i < 3; ++i) {
        Image art_file = LoadImage(TextFormat(DUEL_LIBRARY "/shared/frames/debrisdeco/%s.png",card[i].file));
        CHECK(art_file.data);
        float w = 1.7f*art_file.width, h = 1.7f*art_file.height, x = (i+.5f)*THIRD;
        ImageResize(&art_file,(int)w,(int)h);
        ImageDrawImage(&sheet,art_file,(int)(x-w/2),(int)(400-h),WHITE);
        UnloadImage(art_file);
        caption(&sheet,card[i].name,x,408,26,INK);
        caption(&sheet,card[i].facts,x,438,18,INK);
    }
    street();
    // The winner, the loser and a fan behind it.
    CHECK(town_place(&game.town,footprints,(Object){RECORD_PLAYER,prize_spot.x,prize_spot.y},-1));
    game.moods[SQUIDWARD] = (Mood){.face=FACE_HAPPY};
    game.moods[SPONGEBOB] = (Mood){.face=FACE_HAPPY};
    Vector2 at = {prize_spot.x,prize_spot.y};
    Vector2 host = {at.x-.8f,at.y+1}, rival = {at.x+1.1f,at.y-.9f}, fan = {at.x-1,at.y-.9f};
    clock_at(60);
    stroll(SQUIDWARD,host,host,0,0,false);
    stroll(SQUILLIAM,rival,rival,0,0,true);
    stroll(SPONGEBOB,fan,fan,0,0,true);
    for (int i = 0; i < 4; ++i) {
        bool close = i >= 2, night = i & 1;
        Image shot = shoot((Vector2){at.x-1.4f,at.y-1.4f},close ? ZOOM_MAX : ZOOM_HOME,night ? NIGHT : MORNING);
        float x = i%2*(W+1), y = CARD+i/2*(H+TOP);
        ImageDrawImageRec(&sheet,shot,(Rectangle){(VIEW_W-W)/2.f,(VIEW_H-H)/2.f,W,H},(Vector2){x,y+TOP},WHITE);
        UnloadImage(shot);
        caption(&sheet,TextFormat("In town at %d%%, by %s",close ? 200 : 100,night ? "night" : "day"),x+W/2.f,y+6,22,INK);
    }
    keep(sheet,path);
}

static const char *inside(const char *folder, const char *name)
{
    static char path[1024];
    CHECK(snprintf(path,sizeof path,"%s/%s",folder,name) < (int)sizeof path);
    return path;
}

static void review(const char *folder)
{
    street();
    still(&duel_show,moment(&duel_show,DUEL_TOGETHER,3,.58f));
    keep(shoot(whole_square,ZOOM_HOME,MIDDAY),inside(folder,"1-duel.png"));
    rounds(inside(folder,"2-rounds.png"));
    after_dark(inside(folder,"3-night.png"));
    prizes(inside(folder,"4-prize.png"));
}

/* ---- a town that was played ------------------------------------------------ */

static void act(ActionType type, int value) { editor_action(&game,(Action){type,value}); }

static void build(Kind kind, int x, int y, int facing)
{
    if (!day_build_facing(&game.day,&game.town,(Object){kind,x,y},facing)) {
        fprintf(stderr,"%s doesn't fit at (%d,%d)\n",catalog[kind].name,x,y);
        exit(EXIT_FAILURE);
    }
}

static void shift(Cell from, Cell to, int facing)
{
    int i = town_at(&game.town,footprints,from);
    CHECK(i >= 0 && day_move_facing(&game.day,&game.town,i,to,facing));
}

static void feed(int who, int meals)
{
    FirstDay *d = &game.day;
    while (d->wishes[who].served < meals) {
        d->wishes[who].wait = 0;
        ++d->kitchen.stock[d->wishes[who].food];
        CHECK(day_deliver(d,who,d->wishes[who].served,NULL));
    }
}

// The streets of the stage above, but earned: every home stands where the rules allow it.
static void story_town(unsigned seed)
{
    if (game.city) city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    game.walk_seed = seed;
    game.pointer = (Vector2){-1e4f,-1e4f};
    FirstDay *d = &game.day;
    day_init(d);
    d->sectors = 0xffff;
    d->kitchen.coins = 100000;
    d->kitchen.xp = 1900; // Level 8
    clear_land(8,3,31,28);
    CHECK(day_town(d,&game.town));
    shift(d->opening[0],(Cell){3,16},1);
    build(PINEAPPLE,12,17,1);
    d->harvests = 63;
    ++d->kitchen.stock[BURGER];
    build(DAVE_HOME,16,27,0);
    feed(DAVE,1);
    build(BAKERY,20,5,0);
    build(ROCK_HOME,9,17,1);
    build(MOAI,16,13,0);
    build(HAMMOCK,13,14,0);
    build(NET_STORE,22,28,0);
    build(TREEDOME,25,3,0);
    build(JUDY_HOME,26,17,1);
    feed(SQUIDWARD,2);
    for (int step = 0; step < QUEST_STEPS; ++step) CHECK(day_quest_claim(d,QUEST_STEPS*PEACE_AT_LAST+step,NULL));
    build(TOWER_HOME,TX,TY,0);
    d->newcomer_line[0] = d->newcomer_line[1] = LINES_DONE;
    static const Cell paved[] = {{17,20},{19,18},{17,19},{19,20},{18,20},{18,25},{18,26},{18,27},{18,28}};
    for (size_t i = 0; i < sizeof paved/sizeof *paved; ++i) day_road(d,&game.town,paved[i],true);
    build(STREET_LIGHT,15,20,0);
    build(STREET_LIGHT,19,16,1);
    memset(d->visits,0,sizeof d->visits);
    d->kitchen.coins = 1240;
    CHECK(day_valid(d));
    game.city = city_import(d,11);
    CHECK(game.city && city_attach(game.city,d) && day_town(d,&game.town));
    CHECK(art_sync_civilians(&art,game.city,false));
    story_camera(&game.camera);
    story_neighbors(&game);
    game.sky_ticks = MIDDAY;
}

// What the running game does in a tick, without its files and its loudspeaker.
static void run(int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        ++game.clock.ticks;
        mood_step(&game,1);
        animate_steps(&game,1);
        day_wish_step(&game.day,1);
        story_finds_step(&game,1);
        day_advance_meal(&game.day,1,game.fast,shore_reaction(&game));
        companion_step(&game,1);
        encounter_step(&game,1);
        if (game.message_time > 0) game.message_time -= 1.f/SIM_HZ;
    }
}

static Image screen(void)
{
    viewport_fit(VIEW_W,VIEW_H);
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    BeginMode2D((Camera2D){.zoom=1});
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    menus(&game,&art,true);
    EndMode2D();
    rlDrawRenderBatchActive();
    Image image = LoadImageFromScreen();
    EndDrawing();
    CHECK(image.width == VIEW_W && image.height == VIEW_H);
    return image;
}

static void until(int phase)
{
    for (int i = 0; game.day.duel.phase != phase; ++i) {
        CHECK(i < 120*SIM_HZ);
        run(1);
    }
}

// Click on a control, found the way the player's pointer would.
static void press(ActionType type)
{
    for (float y = 4; y < VIEW_H; y += 8)
        for (float x = 4; x < VIEW_W; x += 8) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type != type) continue;
            editor_action(&game,hit);
            game.pointer = (Vector2){-1e4f,-1e4f};
            return;
        }
    CHECK(!"no such control");
}

// Part of the screen at its own size, below its caption.
enum { STRIP = 34 };
static void panel(Image *sheet, Image shot, Rectangle part, float x, float y, const char *text)
{
    ImageDrawImageRec(sheet,shot,part,(Vector2){x,y+STRIP},WHITE);
    caption(sheet,text,x+part.width/2,y+6,22,INK);
    UnloadImage(shot);
}

static const Rectangle everything = {0,0,VIEW_W,VIEW_H};

// Squilliam's menu, the panel, the walk to the marks.
static void start_picture(const char *path)
{
    enum { W = 639, H = 366 };
    Image sheet = GenImageColor(VIEW_W,VIEW_H+H+2*STRIP,PAPER);
    Vector2 at = game.walkers[SQUILLIAM].position;
    game.camera.center = project(at.x,at.y);
    act(ACT_RESIDENT,SQUILLIAM);
    game.message_time = 0;
    panel(&sheet,screen(),(Rectangle){420,110,W,H},0,VIEW_H+STRIP,"Squilliam's menu leads to the same panel");
    press(ACT_DUEL_PANEL);
    CHECK(game.panel == WORK_PANEL && game.spar_preview);
    panel(&sheet,screen(),everything,0,0,"Squidward's parade panel: Solo, or with Squilliam");
    press(ACT_DUEL_START);
    CHECK(day_dueling(&game.day) && game.panel == NO_PANEL);
    until(WORK_OUTSIDE);
    run((int)moment(&duel_show,DUEL_FIRST,0,.7f));
    panel(&sheet,screen(),(Rectangle){400,192,W,H},VIEW_W-W,VIEW_H+STRIP,"Out on the street, with one timer for both");
    keep(sheet,path);
}

// The finale with everybody who has stopped by then, and a bite in the middle of it.
static void crowd_picture(const char *path)
{
    static const struct { int after; const char *text; } bite[] = {
        {8,"Squilliam eats, both stop playing"}, {20,"The notes in the air fly on"}, {28,"... and fade in both colors"}
    };
    enum { W = 426, H = 440 };
    Image sheet = GenImageColor(VIEW_W,VIEW_H+H+2*STRIP,PAPER);
    run((int)moment(&duel_show,DUEL_TOGETHER,3,.55f)-game.duel.tick);
    int people = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) people += (game.encounters.crowd >> i) & 1;
    CHECK(people == 4);
    panel(&sheet,screen(),everything,0,0,"The finale in a Story town. Four passers-by have stopped to listen");
    TownCamera camera = game.camera;
    game.camera.zoom = ZOOM_MAX;
    game.meals[SQUILLIAM] = (Meal){.food=TOAST,.left=MEAL_TICKS};
    for (int i = 0; i < 3; ++i) {
        run(bite[i].after-(i ? bite[i-1].after : 0));
        panel(&sheet,screen(),(Rectangle){422,72,W,H},i*(W+1),VIEW_H+STRIP,bite[i].text);
    }
    game.camera = camera;
    keep(sheet,path);
}

// The bubble, the pay and where the Record Player went.
static void result_picture(const char *path)
{
    enum { LEFT = 480, H = 330 };
    Image sheet = GenImageColor(VIEW_W,VIEW_H+H+2*STRIP,PAPER);
    until(WORK_READY);
    run(20);
    panel(&sheet,screen(),(Rectangle){352,225,LEFT,H},0,0,"The result waits on Squidward");
    press(ACT_DUEL_CLAIM);
    CHECK(prize_count(&game.day,RECORD_PLAYER) == 1 && prizes_stored(&game.day,RECORD_PLAYER) == 1);
    run(5);
    panel(&sheet,screen(),(Rectangle){241,20,VIEW_W-LEFT-1,H},LEFT+1,0,"The first duel also wins the Record Player");
    game.message_time = 0;
    game.panel = BUILD_PANEL;
    game.build_page = STORAGE_PAGE;
    panel(&sheet,screen(),everything,0,H+STRIP,"It waits under Build > Decor > Storage");
    keep(sheet,path);
}

static void played(const char *folder)
{
    story_town(174); // Here four people happen to be near.
    run(20*SIM_HZ);
    start_picture(inside(folder,"6-start.png"));
    crowd_picture(inside(folder,"7-watchers.png"));
    result_picture(inside(folder,"8-result.png"));
}

// Check the dressed portraits and street poses at the ends of the zoom range.
static void dressed(const char *folder)
{
    story_town(174);
    run(20*SIM_HZ);
    FirstDay *d = &game.day;
    CHECK(outfit_earn(d,OUTFIT_NAVY) && outfit_wear(d,KRABS,OUTFIT_NAVY));
    CHECK(outfit_earn(d,OUTFIT_TUXEDO) && outfit_wear(d,SQUIDWARD,OUTFIT_TUXEDO));
    act(ACT_DUEL_PANEL,SQUILLIAM);
    keep(screen(),inside(folder,"tuxedo-panel.png"));
    press(ACT_DUEL_START);
    until(WORK_OUTSIDE);
    run((int)moment(&duel_show,DUEL_FIRST,0,.7f));
    CHECK(encounter_holds(&game,KRABS));
    game.camera.zoom = ZOOM_MAX;
    keep(screen(),inside(folder,"9-wardrobe.png"));
    game.camera.zoom = ZOOM_MIN;
    keep(screen(),inside(folder,"wide.png"));
    run((int)moment(&duel_show,DUEL_NOTE,3,.6f)-game.duel.tick);
    CHECK(outfit_earn(d,OUTFIT_SQUIDWARD_SANTA) && outfit_wear(d,SQUIDWARD,OUTFIT_SQUIDWARD_SANTA));
    game.sky_ticks = NIGHT;
    keep(screen(),inside(folder,"night-wide.png"));
    game.camera.zoom = ZOOM_HOME;
    keep(screen(),inside(folder,"night.png"));
    game.camera.zoom = ZOOM_MAX;
    keep(screen(),inside(folder,"night-close.png"));
    CHECK(outfit_wear(d,SQUIDWARD,OUTFIT_TUXEDO));
    until(WORK_READY);
    game.sky_ticks = MIDDAY;
    keep(screen(),inside(folder,"result-close.png"));
    game.camera.zoom = ZOOM_MIN;
    keep(screen(),inside(folder,"result-wide.png"));
    game.camera = (TownCamera){project(5,5),ZOOM_MAX};
    keep(screen(),inside(folder,"10-hud.png"));
    press(ACT_DUEL_CLAIM);
    CHECK(prizes_stored(d,RECORD_PLAYER) == 1);
}

/* ---- the film ------------------------------------------------------------- */

static const DuelPlan short_show = {
    .ready = 18, .phrase = {38,34,30,28}, .rest = 2, .bow = {15,15,15,20},
    .together = 70, .hush = 16, .note = 48, .speechless = 14, .thanks = 28, .part = 10
};
enum { WALK_IN = 27, SHORT_FILM = 600, WALK_OFF = 105 };

static void film_frame(const DuelPlan *plan, int frame)
{
    int end = WALK_IN+duel_length(plan);
    Vector2 host = {mark[0].x,mark[0].y}, rival = {mark[1].x,mark[1].y};
    if (frame >= WALK_IN && frame < end) play(plan,frame-WALK_IN);
    else {
        game.duel = (Duel){0};
        game.moods[SQUIDWARD] = (Mood){.face=frame < end ? FACE_NORMAL : FACE_HAPPY};
        game.moods[SQUILLIAM] = (Mood){0};
        if (frame < end) {
            stroll(SQUIDWARD,(Vector2){host.x-1.4f,host.y},host,-10,frame,false);
            stroll(SQUILLIAM,(Vector2){rival.x-1,rival.y},rival,4,frame,true);
        } else {
            // One goes home along the square, the other back to his door.
            stroll(SQUIDWARD,host,(Vector2){host.x,host.y+4},end+4,frame,false);
            stroll(SQUILLIAM,rival,(Vector2){rival.x-1,rival.y},end+12,frame,true);
        }
    }
    clock_at(frame);
    audience(frame,end);
}

// Raw RGBA frames for an encoder. It starts with a look around at 100%.
static void film(const char *path, bool full)
{
    const DuelPlan *plan = full ? &duel_show : &short_show;
    int shown = WALK_IN+duel_length(plan), frames = full ? shown+WALK_OFF : SHORT_FILM;
    FILE *out = strcmp(path,"-") ? fopen(path,"wb") : stdout;
    CHECK(out && shown < frames);
    street();
    for (int i = 0; i < frames; ++i) {
        film_frame(plan,i);
        int nearer = i < 18 ? 0 : (i-18)/2+1, zoom = ZOOM_HOME+nearer < ZOOM_MAX ? ZOOM_HOME+nearer : ZOOM_MAX;
        float t = (zoom-ZOOM_HOME)/(float)(ZOOM_MAX-ZOOM_HOME);
        Vector2 at = {whole_square.x+t*(close_up.x-whole_square.x),whole_square.y+t*(close_up.y-whole_square.y)};
        Image shot = shoot(at,zoom,MIDDAY);
        ImageFormat(&shot,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        CHECK(fwrite(shot.data,4,VIEW_W*VIEW_H,out) == VIEW_W*VIEW_H);
        UnloadImage(shot);
    }
    if (out != stdout) CHECK(!fclose(out));
}

/* ---- the cast sheet ------------------------------------------------------- */

// render/actors.c: 144 px cells at 3x, feet on row 120.
enum { CELL = 144, BASE = 120, SS = 3, COLS = 4, SIDE = CELL*SS };

static Image sheet_cell_image(const Image *all, int who)
{
    return ImageFromImage(*all,(Rectangle){who%COLS*SIDE,who/COLS*SIDE,SIDE,SIDE});
}

// Both men as they stand to each other, three times the size at 100%.
static void cells(const char *path, int n, char **ticks)
{
    enum { W = 620, H = 400, FEET = 340 };
    int columns = n < 4 ? n : 4, rows = (n+columns-1)/columns;
    Image sheet = GenImageColor(columns*W,rows*H,(Color){225,214,186,255});
    street();
    for (int i = 0; i < n; ++i) {
        float tick = (float)atof(ticks[i]);
        play(&duel_show,tick);
        pose_actors(&game,&art);
        Image all = LoadImageFromTexture(art.cast->sheet.texture);
        ImageFlipVertical(&all);
        for (int side = 0; side < DUEL_PLAYERS; ++side) {
            Image cell = sheet_cell_image(&all,side == DUEL_HOST ? SQUIDWARD : SQUILLIAM);
            if (side == DUEL_RIVAL) ImageFlipHorizontal(&cell);
            float x = i%columns*W+W/2+(side ? 1 : -1)*128*SS/2-SIDE/2;
            ImageDrawImageRec(&sheet,cell,(Rectangle){0,0,SIDE,SIDE},(Vector2){x,i/columns*H+FEET-BASE*SS},WHITE);
            UnloadImage(cell);
        }
        UnloadImage(all);
        DuelMoment m = duel_moment(&duel_show,tick);
        ImageDrawText(&sheet,TextFormat("%.5g  beat %d round %d  %.0f/%.0f",tick,m.beat,m.round+1,m.at,m.length),
                      i%columns*W+8,i/columns*H+6,20,(Color){40,60,80,255});
    }
    keep(sheet,path);
}

int main(int argc, char **argv)
{
    CHECK(argc > 1);
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Clarinet duel");
    CHECK(IsWindowReady() && GetRenderWidth() == VIEW_W && GetRenderHeight() == VIEW_H);
    CHECK(art_load(&art));
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(duel_rig(&art.cast->models[SQUIDWARD],DUEL_HOST) && duel_rig(&art.cast->models[SQUILLIAM],DUEL_RIVAL));
    if (!strcmp(argv[1],"--cells")) {
        CHECK(argc > 3);
        cells(argv[2],argc-3,argv+3);
    } else if (!strcmp(argv[1],"--film")) {
        CHECK(argc > 2);
        film(argv[2],argc > 3 && !strcmp(argv[3],"full"));
    } else if (!strcmp(argv[1],"--at")) {
        CHECK(argc > 5);
        street();
        still(&duel_show,(float)atof(argv[3]));
        keep(shoot(whole_square,atoi(argv[4]),strcmp(argv[5],"night") ? MIDDAY : NIGHT),argv[2]);
    } else if (!strcmp(argv[1],"--play")) {
        CHECK(argc > 2);
        played(argv[2]);
    } else if (!strcmp(argv[1],"--wardrobe")) {
        CHECK(argc > 2);
        dressed(argv[2]);
    } else {
        CHECK(argv[1][0] != '-');
        review(argv[1]);
    }
    if (game.city) city_free(game.city);
    art_unload(&art);
    CloseWindow();
    return EXIT_SUCCESS;
}
