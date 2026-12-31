/* The supplied outfits on the four residents who wear them (HEX-279, HEX-300).
 *
 *   outfit_render_test                          silent checks in a hidden window
 *   outfit_render_test --sheets FOLDER          every pose, face and street scene, by outfit
 *   outfit_render_test --panels FOLDER [NAMES]  panels and other maps, all or those in NAMES
 *   outfit_render_test --pictures FOLDER        everybody in a street by day and at night,
 *                                               walking poses, six scenes
 *   outfit_render_test --film FILE              12 seconds of a stroll as raw RGBA frames
 *   outfit_render_test --measure                how far each pose reaches from the feet
 *
 * No audio device and no save files. Without a display only the checks that need
 * no window run, and CTest reports the test as skipped. */
#include "editor.h"
#include "core/city_internal.h"
#include "core/outfits.h"
#include "dialogue.h"
#include "render/boardwalk.h"
#include "render/lighting.h"
#include "render/outfit_art.h"
#include "ui/widgets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { MIDDAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

static Game game;
static Art art;
static Viewport view;

static int free_lot(const FirstDay *day, int kind)
{
    for (int i = 0; i < LOT_COUNT; ++i)
        if (lot_kinds[i] == kind && !day_placed(day,i)) return i;
    return -1;
}

// The Sandbox starter streets as a fully bought Story town. For a group picture
// some spots stay empty, so that nobody ends up behind something.
static void stage_without(const Cell *bare, int count)
{
    if (game.city) city_free(game.city);
    game_init(&game);
    static Town plan, starter;
    plan = game.town;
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
        bool leave = false;
        for (int j = 0; j < count; ++j) leave = leave || (bare[j].x == at.x && bare[j].y == at.y);
        if (leave) continue;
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
    // The signs to the other maps and the places for a few jobs
    static const int more[] = {NET_LOT,FIELDS_LOT,LAGOON_LOT,TICKI_LOT,DAVE_LOT,GYM_LOT,MUSEUM_LOT};
    for (size_t i = 0; i < sizeof more/sizeof *more; ++i)
        for (int at = 0; at < TOWN_SIZE*TOWN_SIZE && !day_placed(day,more[i]); ++at) {
            Cell c = {TOWN_SIZE-1-at%TOWN_SIZE,at/TOWN_SIZE};
            Town trial = game.town;
            if (!town_place(&trial,footprints,(Object){lot_kinds[more[i]],c.x,c.y},-1)) continue;
            day->lots[more[i]] = c;
            CHECK(day_town(day,&game.town));
        }

    // An import checks that every lot was earned. Adopt an empty town with the
    // same land and then lay out the stage.
    static FirstDay staged, empty;
    staged = *day;
    day_init(&empty);
    empty.sectors = 0xffff;
    game.city = city_import(&empty,11);
    CHECK(game.city && city_attach(game.city,day));
    *day = staged;
    story_neighbors(&game);
    for (int i = 0; i < extras; ++i) {
        game.town.flipped[game.town.count] = false;
        game.town.objects[game.town.count++] = extra[i];
    }
    for (int i = 0; i < OUTFIT_WEARERS; ++i) CHECK(day_present(day,i) || i == DAVE);
}

static void wear(int outfit)
{
    game.day.outfits |= UINT32_C(1) << outfit;
    CHECK(outfit_wear(&game.day,outfit_defs[outfit].who,outfit));
}

static void stand(int who, float x, float y)
{
    Walker *w = &game.walkers[who];
    w->position = (Vector2){x,y};
    w->cell = game.neighbors[who] = (Cell){(int)lroundf(x),(int)lroundf(y)};
    w->phase = STROLL;
    game.gait[who] = (Gait){0};
}

static void stage(void) { stage_without(NULL,0); }

static void hide_all(void)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) stand(i,-40,-40);
}

static void look(float x, float y, int zoom)
{
    game.camera = (TownCamera){project(x,y),zoom};
}

static void set_clock(double ticks)
{
    game.clock.ticks = (unsigned long long)ticks;
    game.clock.remainder = ticks-(double)game.clock.ticks;
}

static void draw_world(void)
{
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
}

static Image shot_on(void (*draw)(void), Color back)
{
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(back);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    draw();
    EndMode2D();
    Image image = LoadImageFromScreen();
    EndDrawing();
    CHECK(image.width == GetRenderWidth() && image.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return image;
}

static Image shot(void) { return shot_on(draw_world,BLACK); }

static void keep(Image image, const char *folder, const char *name)
{
    CHECK(ExportImage(image,TextFormat("%s/%s.png",folder,name)));
    UnloadImage(image);
}

static const char *slug(int outfit)
{
    static const char *const names[OUTFIT_COUNT] = {
        "abrasive","tuxedo","santa","squidward-santa","tree","skeleton","mummy","cupid","anchor","martian","navy"
    };
    return names[outfit];
}

/* ---- pictures -------------------------------------------------------------- */

// One pose cut out of the town, with the feet always at the same place.
static void place(Image *sheet, int who, int col, int row, int w, int h)
{
    Image image = shot();
    Rectangle b = resident_box(&game,who);
    float x = view.x+view.scale*(b.x+b.width/2), y = view.y+view.scale*(b.y+b.height);
    Rectangle from = {roundf(x-w/2.f),roundf(y-h+.12f*h),w,h};
    ImageDrawImageRec(sheet,image,from,(Vector2){col*w,row*h},WHITE);
    UnloadImage(image);
}

static void still(int who)
{
    game.gait[who] = (Gait){0};
    game.meals[who] = (Meal){0};
    game.celebration_left[who] = 0;
    game.moods[who].face = FACE_NORMAL;
    set_clock(20);
}

/* ---- everything that happens to them in the street -------------------------- */

typedef enum {
    CLARINET, PARADE, GIFT, KARATE, WAND, RIDER, STUMBLE, JIG, HELLO, NETS, SNAG, PAJAMAS, NAPPING,
    LIFT, BUILDING, MOVING, FURRY, SCENE_COUNT
} Scene;
static const char *const scene_names[SCENE_COUNT] = {
    "clarinet","parade","gift","karate","wand","rider","stumble","jig","hello","nets","snag","pajamas","nap",
    "lift","builder","moving","fur"
};

static bool plays(Scene s, int who)
{
    switch (s) {
    case CLARINET: case PARADE: case PAJAMAS: return who == SQUIDWARD;
    case GIFT: case KARATE: case WAND: return who == SPONGEBOB;
    case RIDER: return who != SPONGEBOB;
    case NETS: return who == SPONGEBOB || who == PATRICK;
    case SNAG: return who == PATRICK || who == SQUIDWARD;
    case NAPPING: case LIFT: case BUILDING: case MOVING: return who == PATRICK;
    default: return true;
    }
}

static const Vector2 corner = {14,29};

static void street(int kind, int lead, unsigned audience, int length, int frame)
{
    game.encounters = (Encounters){.kind=kind,.lead=lead,.audience=audience,.left=length-frame,.lift_scale=1};
}

// Puts one resident into a scene, with the others it needs beside them.
static void play(Scene s, int who, int frame)
{
    FirstDay *d = &game.day;
    game.encounters = (Encounters){0};
    game.clarinet_left = game.parade_ticks = game.lift_ticks = game.spar_ticks = 0;
    game.moving = -1;
    game.receiving[who] = (GiftReaction){0};
    memset(d->work,0,sizeof d->work);
    memset(d->trips,0,sizeof d->trips);
    memset(d->fur_ticks,0,sizeof d->fur_ticks);
    d->builder = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) if (i != who) stand(i,3,33);
    stand(who,corner.x,corner.y);
    set_clock(20+frame);
    int other = who == PATRICK ? SQUIDWARD : PATRICK;
    switch (s) {
    case CLARINET: game.clarinet_left = CLARINET_TICKS-frame; break;
    case PARADE:
        d->work[who] = (IndoorJob){WORK_OUTSIDE,1000};
        game.parade_ticks = frame;
        game.gait[who] = (Gait){.distance=frame,.weight=1};
        break;
    case GIFT:
        game.receiving[who] = (GiftReaction){.food=BOUQUET,.left=GIFT_TICKS-frame,.from={640,300}};
        break;
    case KARATE:
        d->work[SANDY] = (IndoorJob){WORK_SPAR,1000};
        game.spar_ticks = frame;
        stand(SANDY,corner.x+1,corner.y-1);
        break;
    case WAND: case RIDER:
        street(GIANT_BUBBLE,-1,0,BUBBLE_TICKS,frame);
        if (s == WAND) stand(other,corner.x+2,corner.y);
        else stand(SPONGEBOB,corner.x-2,corner.y);
        game.encounters.rider = (s == WAND ? other : who)+1;
        break;
    case STUMBLE: street(STREET_STUMBLE,who,0,STUMBLE_TICKS,frame); break;
    case JIG: street(STREET_JIG,who,0,JIG_TICKS,frame); break;
    case HELLO:
        stand(other,corner.x+2,corner.y);
        street(STREET_HELLO,who,1u<<other,HELLO_TICKS,frame);
        break;
    case NETS:
        d->trips[0] = (FishingTrip){.members=1<<who,.ticks=1000};
        game.walkers[who].phase = FISHING;
        game.walkers[who].breath = frame*.06f;
        game.gait[who] = (Gait){.distance=frame,.weight=1};
        break;
    case SNAG:
        stand(PATRICK,corner.x,corner.y);
        stand(SQUIDWARD,corner.x+1.2f,corner.y-1.2f);
        street(NET_COMPLAINT,-1,0,COMPLAINT_TICKS_LIVE,frame);
        game.encounters.snag = true;
        break;
    case PAJAMAS: street(PARTY_COMPLAINT,-1,0,COMPLAINT_TICKS_LIVE,frame); break;
    case NAPPING: street(STREET_NAP,-1,0,6*SIM_HZ,frame); break;
    case LIFT: case MOVING: {
        d->work[who] = (IndoorJob){WORK_OUTSIDE,1000};
        game.lift_ticks = 20+frame;
        Cell c = d->lots[PATRICK_LOT];
        stand(who,c.x+.5f,c.y+.5f);
        if (s == MOVING) game.moving = day_lot_index(d,PATRICK_LOT);
        break;
    }
    case BUILDING: d->builder = 1; break;
    case FURRY: d->fur_ticks[who] = 100; break;
    default: break;
    }
}

static void scene_sheet(const char *folder, const char *name, int who)
{
    enum { COLS = 6, W = 250, H = 270 };
    static const int frames[SCENE_COUNT][3] = {
        [CLARINET]={12,40,70}, [PARADE]={5,17,33}, [GIFT]={16,43,62}, [KARATE]={10,25,56}, [WAND]={30,60,90},
        [RIDER]={40,70,90}, [STUMBLE]={14,30,60}, [JIG]={12,30,54}, [HELLO]={16,30,60}, [NETS]={5,20,35},
        [SNAG]={40,66,92}, [PAJAMAS]={10,30,60}, [NAPPING]={10,40,70}, [LIFT]={14,40,60}, [BUILDING]={3,13,29},
        [MOVING]={10,20,30}, [FURRY]={0,12,30}
    };
    int count = 0;
    for (int s = 0; s < SCENE_COUNT; ++s) count += plays(s,who);
    Image sheet = GenImageColor(COLS*W,(3*count+COLS-1)/COLS*H,BLACK);
    int at = 0;
    for (int s = 0; s < SCENE_COUNT; ++s) {
        if (!plays(s,who)) continue;
        for (int f = 0; f < 3; ++f, ++at) {
            still(who);
            play(s,who,frames[s][f]);
            Vector2 p = game.walkers[who].position;
            look(p.x-1,p.y-1,ZOOM_MAX);
            place(&sheet,who,at%COLS,at/COLS,W,H);
            if (!f) ImageDrawText(&sheet,scene_names[s],at%COLS*W+4,at/COLS*H+4,20,WHITE);
        }
    }
    play(FURRY,who,0);
    game.day.fur_ticks[who] = 0;
    keep(sheet,folder,TextFormat("%s-scenes",name));
}

/* ---- group pictures and the film ------------------------------------------------ */

// Where somebody stands and in what. -1 is the usual clothes.
typedef struct { int who, outfit; float x, y; } Mark;

// A resident has one outfit on at a time, so a group takes a few passes with the
// same camera. Each pixel is from the pass that differs most from the empty street.
static void add_pass(Image *all, const Image *empty, const Image *pass)
{
    Color *to = all->data;
    const Color *none = empty->data, *from = pass->data;
    CHECK(all->format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 && pass->format == all->format);
    for (int i = 0; i < all->width*all->height; ++i) {
        #define FAR(c) (abs((c).r-none[i].r)+abs((c).g-none[i].g)+abs((c).b-none[i].b))
        if (FAR(from[i]) > FAR(to[i])) to[i] = from[i];
        #undef FAR
    }
}

// The next residents who can be there together, some cells further down the street
// or standing still. False when everybody had their turn.
static bool next_pass(const Mark *marks, int count, unsigned *done, float walked)
{
    static const float frames[OUTFIT_WEARERS] = {[KRABS]=17,[SPONGEBOB]=26,[PATRICK]=29,[SQUIDWARD]=22}; // Per cell
    hide_all();
    game.day.outfits = (UINT32_C(1) << OUTFIT_COUNT)-1;
    unsigned busy = 0;
    for (int i = 0; i < count; ++i) {
        Mark m = marks[i];
        if (*done & (1u<<i) || busy & (1u<<m.who)) continue;
        *done |= 1u<<i;
        busy |= 1u<<m.who;
        CHECK(outfit_wear(&game.day,m.who,m.outfit));
        stand(m.who,m.x+walked,m.y);
        if (walked > 0) game.gait[m.who] = (Gait){.distance=(m.x+walked)*frames[m.who]+17*i,.weight=1};
    }
    return busy != 0;
}

static Image group(const Mark *marks, int count, float walked)
{
    hide_all();
    Image empty = shot(), all = ImageCopy(empty);
    for (unsigned done = 0; next_pass(marks,count,&done,walked);) {
        // Santa Squidward grins on a walk.
        game.moods[SQUIDWARD].face = FACE_NORMAL;
        if (walked > 0 && outfit_worn(&game.day,SQUIDWARD) == OUTFIT_SQUIDWARD_SANTA) game.moods[SQUIDWARD].face = FACE_HAPPY;
        Image pass = shot();
        add_pass(&all,&empty,&pass);
        UnloadImage(pass);
    }
    UnloadImage(empty);
    return all;
}

static bool resize(int width, int height)
{
    int steady = 0;
    for (int i = 0; i < 200 && steady < 5; ++i) {
        bool fits = GetRenderWidth() == width && GetRenderHeight() == height;
        steady = fits ? steady+1 : 0;
        if (!fits) SetWindowSize(width,height);
        BeginDrawing();
        EndDrawing();
        WaitTime(.01);
    }
    view = viewport_fit(width,height);
    return steady == 5;
}

// The street past the pineapple, all the way through the town. Sandy's dome, the
// cinema, the town's sign, a coral and one lamp would be in front of somebody.
static void main_street(void)
{
    static const Cell bare[] = {{5,22},{22,31},{22,20},{28,22},{21,25}};
    stage_without(bare,sizeof bare/sizeof *bare);
    for (int x = 0; x < TOWN_SIZE; ++x) town_path(&game.town,footprints,(Cell){x,21},true);
    game.gary.visible = false;
}

static void lineup(const char *folder)
{
    static const Mark marks[] = {
        {SPONGEBOB,-1,20,21}, {SPONGEBOB,OUTFIT_ABRASIVE,22.05f,21}, {SPONGEBOB,OUTFIT_SANTA,24.1f,21},
        {SPONGEBOB,OUTFIT_SKELETON,26.1f,21}, {SPONGEBOB,OUTFIT_CUPID,28.15f,21}, {SPONGEBOB,OUTFIT_ANCHOR,30.2f,21},
        {PATRICK,-1,20,23.75f}, {PATRICK,OUTFIT_TREE,20,26.2f}, {PATRICK,OUTFIT_MUMMY,20,28.68f},
        {PATRICK,OUTFIT_MARTIAN,20,31.15f},
        {SQUIDWARD,-1,17.55f,21}, {SQUIDWARD,OUTFIT_TUXEDO,16.3f,21}, {SQUIDWARD,OUTFIT_SQUIDWARD_SANTA,15.05f,21},
        {KRABS,-1,20,18.7f}, {KRABS,OUTFIT_NAVY,20,17.05f}
    };
    CHECK(resize(1600,720));
    main_street();
    set_clock(15); // Patrick hops in his idle clip. Here he lands.
    look(20-.3f,21-.3f,ZOOM_MAX);
    for (int night = 0; night < 2; ++night) {
        game.sky_ticks = night ? NIGHT : MIDDAY;
        keep(group(marks,sizeof marks/sizeof *marks,0),folder,night ? "2-night" : "1-lineup");
    }
    CHECK(resize(VIEW_W,VIEW_H));
}

static void walks(const char *folder)
{
    enum { POSES = 6, ROWS = 6, W = 156, H = 226, LABEL = 34, GAP = 36 };
    const Color ink = {18,60,74,255};
    Image sheet = GenImageColor(2*POSES*W+GAP,ROWS*(H+LABEL),ink);
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        int who = outfit_defs[i].who, left = i/ROWS*(POSES*W+GAP), top = i%ROWS*(H+LABEL);
        stage();
        hide_all();
        wear(i);
        stand(who,28,32);
        look(28,32,ZOOM_MAX);
        const float cycle = art.cast->models[who].clips[1].count; // One step with each foot
        for (int f = 0; f < POSES; ++f) {
            game.gait[who] = (Gait){.distance=f*cycle/POSES,.weight=1};
            Image image = shot();
            ImageDrawImageRec(&sheet,image,(Rectangle){(image.width-W)/2,image.height/2-H+13,W,H},
                              (Vector2){left+f*W,top+LABEL},WHITE);
            UnloadImage(image);
        }
        ImageDrawTextEx(&sheet,art.title,TextFormat("%s: %s",resident_names[who],outfit_defs[i].name),
                        (Vector2){left+10,top+4},27,1,WHITE);
    }
    keep(sheet,folder,"3-walk");
}

// Raw frames for ffmpeg, 60 a second.
static void film(const char *path)
{
    enum { FPS = 60, SECONDS = 12 };
    const float pace = .83f; // Seconds per cell, between the slowest and the fastest of them
    static const Mark column[] = {
        {SQUIDWARD,OUTFIT_SQUIDWARD_SANTA,1,21}, {PATRICK,OUTFIT_TREE,2.7f,21}, {SPONGEBOB,OUTFIT_SANTA,4.7f,21},
        {KRABS,OUTFIT_NAVY,6.6f,21}, {SPONGEBOB,OUTFIT_ANCHOR,8.4f,21}, {PATRICK,OUTFIT_MARTIAN,10.4f,21},
        {SPONGEBOB,OUTFIT_ABRASIVE,12.3f,21}, {SQUIDWARD,OUTFIT_TUXEDO,13.8f,21}, {SPONGEBOB,OUTFIT_CUPID,15.7f,21},
        {PATRICK,OUTFIT_MUMMY,17.6f,21}, {SPONGEBOB,OUTFIT_SKELETON,19.5f,21}
    };
    FILE *out = fopen(path,"wb");
    CHECK(out);
    main_street();
    for (int i = 0; i < FPS*SECONDS; ++i) {
        float walked = .01f+i/(FPS*pace);
        set_clock(900+(double)i*SIM_HZ/FPS);
        look(10.2f+walked-1.1f,21-1.1f,ZOOM_MAX-1);
        Image all = group(column,sizeof column/sizeof *column,walked);
        CHECK(all.width == VIEW_W && all.height == VIEW_H);
        CHECK(fwrite(all.data,4,VIEW_W*VIEW_H,out) == VIEW_W*VIEW_H);
        UnloadImage(all);
    }
    fclose(out);
}

static void sheets(const char *folder)
{
    enum { COLS = 6, W = 250, H = 250 };
    static const Vector2 spot = {14,29};
    for (int i = -OUTFIT_WEARERS; i < OUTFIT_COUNT; ++i) {
        int who = i < 0 ? i+OUTFIT_WEARERS : outfit_defs[i].who;
        if (who == DAVE) continue;
        stage();
        for (int k = 0; k < RESIDENT_COUNT; ++k) if (k != who) stand(k,3,33);
        if (i >= 0) wear(i);
        stand(who,spot.x,spot.y);
        look(spot.x-1,spot.y-1,ZOOM_MAX);
        Image sheet = GenImageColor(COLS*W,4*H,BLACK);
        for (int f = 0; f < FACE_COUNT; ++f) {
            still(who);
            game.moods[who].face = f;
            place(&sheet,who,f,0,W,H);
        }
        still(who); // A blink and the usual pose the other way round.
        for (int t = 0; t < 400; ++t)
            if ((t+31*(who+1))%(109+who*7) == 1) { set_clock(t); break; }
        place(&sheet,who,4,0,W,H);
        still(who);
        game.walkers[who].left = true;
        place(&sheet,who,5,0,W,H);
        game.walkers[who].left = false;
        for (int f = 0; f < COLS; ++f) {
            still(who);
            game.gait[who] = (Gait){.distance=f*60.f/COLS,.weight=1};
            place(&sheet,who,f,1,W,H);
        }
        static const int bites[COLS] = {4,10,16,22,31,40};
        for (int f = 0; f < COLS; ++f) {
            still(who);
            game.meals[who] = (Meal){.food=f%2 ? BURGER : BURGER,.left=MEAL_TICKS-bites[f],
                                     .from={VIEW_W/2,VIEW_H/2}};
            place(&sheet,who,f,2,W,H);
        }
        for (int f = 0; f < COLS; ++f) {
            still(who);
            game.celebration_left[who] = CELEBRATION_TICKS-(4+f*9);
            place(&sheet,who,f,3,W,H);
        }
        char name[32];
        if (i < 0) snprintf(name,sizeof name,"usual-%d",who);
        else snprintf(name,sizeof name,"%s",slug(i));
        keep(sheet,folder,name);
        still(who);
        scene_sheet(folder,name,who);
    }
}

/* ---- measures ---------------------------------------------------------------- */

enum { CELL = 144, BASE = 120, SHEET_COLS = 4 };

// A resident as drawn for the town, in the full resolution of the actor sheet.
static Image cell_of(int slot)
{
    pose_actors(&game,&art);
    Image sheet = LoadImageFromTexture(art.cast->sheet.texture);
    int side = sheet.width/SHEET_COLS;
    ImageFlipVertical(&sheet);
    ImageCrop(&sheet,(Rectangle){slot%SHEET_COLS*side,slot/SHEET_COLS*side,side,side});
    return sheet;
}

// The part of it that's drawn, in street pixels relative to the feet.
typedef struct { float left, top, right, bottom; } Reach;

static Reach reach_of(int slot, float (*bands)[2], int band, int count)
{
    Image cell = cell_of(slot);
    int side = cell.width;
    float unit = side/(float)CELL;
    Reach r = {INFINITY,INFINITY,-INFINITY,-INFINITY};
    const Color *pixels = cell.data;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            if (!pixels[y*side+x].a) continue;
            float px = x/unit-CELL/2.f, py = y/unit-BASE;
            r.left = fminf(r.left,px);
            r.right = fmaxf(r.right,px+1/unit);
            r.top = fminf(r.top,py);
            r.bottom = fmaxf(r.bottom,py+1/unit);
            int b = (int)floorf(-py/band);
            if (bands && b >= 0 && b < count) {
                bands[b][0] = fminf(bands[b][0],px);
                bands[b][1] = fmaxf(bands[b][1],px);
            }
        }
    UnloadImage(cell);
    return r;
}

static void grow(Reach *all, Reach r)
{
    *all = (Reach){fminf(all->left,r.left),fminf(all->top,r.top),fmaxf(all->right,r.right),fmaxf(all->bottom,r.bottom)};
}

static void measure(void)
{
    enum { BANDS = 13 };
    for (int i = -OUTFIT_WEARERS; i < OUTFIT_COUNT; ++i) {
        int who = i < 0 ? i+OUTFIT_WEARERS : outfit_defs[i].who;
        if (who == DAVE) continue;
        stage();
        for (int k = 0; k < RESIDENT_COUNT; ++k) if (k != who) stand(k,3,33);
        if (i >= 0) wear(i);
        printf("%s\n",i < 0 ? TextFormat("usual-%d",who) : slug(i));
        const Reach none = {INFINITY,INFINITY,-INFINITY,-INFINITY};
        Reach all = none;
        float bands[BANDS][2];
        for (int b = 0; b < BANDS; ++b) bands[b][0] = INFINITY, bands[b][1] = -INFINITY;
        stand(who,corner.x,corner.y);
        for (int f = 0; f < 120; f += 6) {
            still(who);
            set_clock(f);
            grow(&all,reach_of(who,bands,10,BANDS));
        }
        printf("  idle      %6.1f %6.1f  top %6.1f bottom %5.1f\n   bands",all.left,all.right,all.top,all.bottom);
        for (int b = 0; b < BANDS; ++b) if (bands[b][1] > bands[b][0]) printf(" %d:%.0f..%.0f",b*10,bands[b][0],bands[b][1]);
        printf("\n");
        all = none;
        for (int f = 0; f < 60; f += 2) {
            still(who);
            game.gait[who] = (Gait){.distance=f,.weight=1};
            grow(&all,reach_of(who,NULL,10,0));
        }
        printf("  walk      %6.1f %6.1f  top %6.1f bottom %5.1f\n",all.left,all.right,all.top,all.bottom);
        all = none;
        for (int f = 0; f < MEAL_TICKS; f += 2) {
            still(who);
            game.meals[who] = (Meal){.food=BURGER,.left=MEAL_TICKS-f,.from={VIEW_W/2,VIEW_H/2}};
            grow(&all,reach_of(who,NULL,10,0));
        }
        printf("  meal      %6.1f %6.1f  top %6.1f bottom %5.1f\n",all.left,all.right,all.top,all.bottom);
        all = none;
        for (int f = 0; f < CELEBRATION_TICKS; f += 2) {
            still(who);
            game.celebration_left[who] = CELEBRATION_TICKS-f;
            grow(&all,reach_of(who,NULL,10,0));
        }
        printf("  cheer     %6.1f %6.1f  top %6.1f bottom %5.1f\n",all.left,all.right,all.top,all.bottom);
        for (int s = 0; s < SCENE_COUNT; ++s) {
            if (!plays(s,who) || s == NAPPING || s == BUILDING || s == MOVING || s == FURRY) continue;
            all = none;
            for (int f = 0; f < 120; f += 4) {
                still(who);
                play(s,who,f);
                grow(&all,reach_of(who,NULL,10,0));
            }
            printf("  %-9s %6.1f %6.1f  top %6.1f bottom %5.1f\n",scene_names[s],all.left,all.right,all.top,all.bottom);
        }
    }
}

/* ---- checks -------------------------------------------------------------------- */

static bool same(Image a, Image b)
{
    return a.width == b.width && a.height == b.height && a.format == b.format &&
           !memcmp(a.data,b.data,(size_t)GetPixelDataSize(a.width,a.height,a.format));
}

static bool equal(Rectangle a, Rectangle b)
{
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

static bool close_to(float a, float b, float room) { return fabsf(a-b) <= room; }

static bool nothing_read(void)
{
    static const OutfitArt none;
    return !memcmp(&art.cast->outfits,&none,sizeof none);
}

static int skins(void)
{
    int count = 0;
    for (int i = 0; i < OUTFIT_COUNT; ++i) count += art.cast->outfits.skin[i].id != 0;
    return count;
}

static void change(int who, int outfit)
{
    game.day.outfits = (UINT32_C(1) << OUTFIT_COUNT)-1;
    CHECK(outfit_wear(&game.day,who,outfit));
}

// The parts are posed with the joints of the resident's own model.
static void check_rigs(void)
{
    static const struct { int who; const char *name; } wearers[] = {
        {KRABS,"krabs"}, {SPONGEBOB,"spongebob"}, {PATRICK,"patrick"}, {SQUIDWARD,"squidward"}
    };
    for (int i = 0; i < 4; ++i) {
        char path[1024];
        RigData own = {0}, extra = {0};
        snprintf(path,sizeof path,"%sassets/desktop/rigs/%s.rig",GetApplicationDirectory(),wearers[i].name);
        CHECK(rig_load(&own,path));
        snprintf(path,sizeof path,"%sassets/desktop/rigs/%s-outfits.rig",GetApplicationDirectory(),wearers[i].name);
        CHECK(rig_load(&extra,path));
        CHECK(extra.bones && extra.bones <= own.bones);
        for (int j = 0; j < extra.bones; ++j) CHECK(!strcmp(extra.names[j],own.names[j]));
        CHECK(wearers[i].who == SPONGEBOB || extra.clips[0].count == MEAL_TICKS);
        if (wearers[i].who == SPONGEBOB) CHECK(extra.clips[1].count == 45);
        if (wearers[i].who == SQUIDWARD) CHECK(extra.clips[1].count == 60);
        rig_free(&own);
        rig_free(&extra);
    }
}

// Files are read when somebody has them on, and a town without outfits reads none.
static void check_loading(void)
{
    static const int sets[2][4] = {
        {OUTFIT_SANTA,OUTFIT_TREE,OUTFIT_TUXEDO,OUTFIT_NAVY},
        {OUTFIT_CUPID,OUTFIT_MUMMY,OUTFIT_SQUIDWARD_SANTA,OUTFIT_NAVY}
    };
    outfit_art_sync(&art,NULL);
    stage();
    static const int all[] = {KRABS,SPONGEBOB,PATRICK,SQUIDWARD};
    for (int i = 0; i < 4; ++i) stand(all[i],14+2*i,28);
    look(16,27,ZOOM_HOME);
    set_clock(20);
    Image before = shot();
    CHECK(nothing_read());
    for (int i = 0; i < 4; ++i) {
        Dress d = resident_dress(&art,&game,all[i]);
        CHECK(d.outfit == -1 && d.skin.id == art.cast->skin[all[i]].id && !d.vertices && !d.meal && !d.hand.skin.a);
        CHECK(resident_picture(&art,&game.day,all[i],FACE_NORMAL).id == art.people[all[i]].id);
        for (int f = 1; f < FACE_COUNT; ++f)
            CHECK(resident_picture(&art,&game.day,all[i],f).id == art.expressions[all[i]][f-1].id);
    }
    CHECK(nothing_read());

    for (int set = 0; set < 2; ++set) {
        for (int i = 0; i < 4; ++i) change(outfit_defs[sets[set][i]].who,sets[set][i]);
        Image dressed = shot();
        CHECK(!same(before,dressed));
        UnloadImage(dressed);
        CHECK(skins() == 4); // Only what they wear, also after they change.
        for (int i = 0; i < 4; ++i) {
            int outfit = sets[set][i];
            Dress d = resident_dress(&art,&game,outfit_defs[outfit].who);
            CHECK(d.outfit == outfit && d.skin.id == art.cast->outfits.skin[outfit].id && d.skin.id);
        }
    }
    // Somebody who isn't in town yet needs no clothes.
    int opened = game.day.lots[PATRICK_LOT].x;
    game.day.lots[PATRICK_LOT].x = -1;
    CHECK(!day_present(&game.day,PATRICK));
    outfit_art_sync(&art,&game.day);
    CHECK(!art.cast->outfits.skin[OUTFIT_MUMMY].id && skins() == 3);
    game.day.lots[PATRICK_LOT].x = opened;

    for (int i = 0; i < 4; ++i) change(all[i],-1);
    Image after = shot();
    CHECK(!skins() && same(before,after));
    UnloadImage(after);

    // An outfit whose files can't be used leaves the usual clothes on.
    art.cast->outfits.unusable[OUTFIT_NAVY] = true;
    change(KRABS,OUTFIT_NAVY);
    after = shot();
    CHECK(resident_dress(&art,&game,KRABS).outfit == -1 && !skins() && same(before,after));
    UnloadImage(after);
    UnloadImage(before);
    outfit_art_sync(&art,NULL);
    CHECK(nothing_read());
}

static void check_pictures(void)
{
    stage();
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        int who = outfit_defs[i].who;
        Texture2D front = outfit_picture(&art,i);
        CHECK(front.id && front.id != art.people[who].id && front.id == outfit_picture(&art,i).id);
        change(who,i);
        CHECK(resident_picture(&art,&game.day,who,FACE_NORMAL).id == front.id);
        for (int f = 1; f < FACE_COUNT; ++f) {
            Texture2D face = resident_picture(&art,&game.day,who,f);
            CHECK(face.id && face.id != art.expressions[who][f-1].id);
            // Another mood is another drawing of the same size, or the first one again.
            CHECK(face.id == front.id || close_to(face.height,front.height,9));
        }
        Rectangle face = picture_face(&game.day,who);
        CHECK(face.width > 0 && face.height > 0 && face.x >= 0 && face.y >= 0 &&
              face.x+face.width <= front.width && face.y+face.height <= front.height);
        Rectangle box = {10,20,50,100}, frame = picture_frame(&art,who,front,box);
        CHECK(frame.y == box.y && frame.height == box.height && close_to(frame.x+frame.width/2,35,.01f) &&
              close_to(frame.width/frame.height,front.width/(float)front.height,.001f));
        Rectangle body = picture_body(&art,&game.day,who,front,box);
        CHECK(close_to(body.y+body.height,120,.01f) && body.height >= box.height);
        CHECK(equal(picture_frame(&art,who,art.people[who],box),box));
        change(who,-1);
        CHECK(!picture_face(&game.day,who).width);
    }
    CHECK(!outfit_picture(&art,-1).id && !outfit_picture(&art,OUTFIT_COUNT).id);
}

static void alone(int who, int outfit)
{
    hide_all();
    change(who,outfit);
    outfit_art_sync(&art,&game.day);
    still(who);
    stand(who,corner.x,corner.y);
    look(corner.x-1,corner.y-1,ZOOM_HOME);
}

// Neighbors in the actor sheet begin where the cell ends.
static Reach fitting(int slot)
{
    Reach r = reach_of(slot,NULL,10,0);
    CHECK(r.left > -CELL/2 && r.right < CELL/2 && r.top > -BASE && r.bottom < CELL-BASE);
    return r;
}

static void check_job_walks(void)
{
    stage();
    for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) {
        const OutfitJobDef *job = &outfit_job_defs[i];
        if (job->place != JOB_WANDER) continue;
        int who = outfit_defs[job->outfit].who;
        alone(who,job->outfit);
        game.gait[who] = (Gait){.distance=11,.weight=1};
        Image stroll = cell_of(who);
        Image parade = {0};
        if (who == SQUIDWARD) {
            game.day.work[who] = (IndoorJob){WORK_OUTSIDE,work_duration(who)};
            CHECK(parading(&game,who));
            parade = cell_of(who);
            game.day.work[who] = (IndoorJob){0};
        }
        game.day.outfit_jobs[i] = (IndoorJob){WORK_OUTSIDE,job->ticks};
        Image walk = cell_of(who);
        CHECK(!same(stroll,walk));
        if (who == SQUIDWARD) {
            CHECK(!same(walk,parade));
            UnloadImage(parade);
        }
        CHECK(!parading(&game,who));
        UnloadImage(stroll);
        UnloadImage(walk);
        for (int t = 0; t < 60; t += 5) {
            game.gait[who].distance = t;
            Reach bounds = fitting(who);
            CHECK(bounds.bottom-bounds.top > 50 && bounds.right-bounds.left > 15);
        }
        change(who,-1);
        CHECK(!parading(&game,who));
        Image changed = cell_of(who);
        outfit_art_sync(&art,NULL); // Reopen in the usual clothes, still on the same job.
        Image resumed = cell_of(who);
        CHECK(same(changed,resumed) && !skins());
        game.day.outfit_jobs[i] = (IndoorJob){WORK_READY,0};
        Image finished = cell_of(who);
        CHECK(!same(resumed,finished));
        UnloadImage(changed);
        UnloadImage(resumed);
        UnloadImage(finished);
        game.day.outfit_jobs[i] = (IndoorJob){0};
    }
}

static void check_poses(void)
{
    stage();
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        int who = outfit_defs[i].who;
        alone(who,i);
        Image front = cell_of(who), usual;
        for (int f = 1; f < FACE_COUNT; ++f) {
            game.moods[who].face = f;
            Image face = cell_of(who);
            CHECK(!same(front,face));
            UnloadImage(face);
        }
        still(who);
        change(who,-1);
        usual = cell_of(who);
        CHECK(!same(front,usual));
        UnloadImage(usual);
        UnloadImage(front);
        change(who,i);
        for (int f = 0; f < 60; f += 8) {
            game.gait[who] = (Gait){.distance=f,.weight=1};
            fitting(who);
        }
        for (int f = 1; f < MEAL_TICKS; f += 6) {
            still(who);
            game.meals[who] = (Meal){.food=BURGER,.left=MEAL_TICKS-f,.from={VIEW_W/2,VIEW_H/2}};
            fitting(who);
            if (who == SPONGEBOB) continue;
            Vector2 mouth = art.cast->dressed_mouth[who];
            CHECK(resident_dress(&art,&game,who).meal && fabsf(mouth.x) < .5f && mouth.y < -.35f && mouth.y > -1.1f);
        }
        // Patrick's cartwheel takes up nearly all of it.
        for (int f = 1; f < CELEBRATION_TICKS; f += who == PATRICK ? 1 : 6) {
            still(who);
            game.celebration_left[who] = CELEBRATION_TICKS-f;
            fitting(who);
        }
        for (int s = 0; s < SCENE_COUNT; ++s) {
            if (!plays(s,who) || s == NAPPING || s == BUILDING || s == MOVING || s == FURRY) continue;
            for (int f = 4; f < 100; f += 24) {
                still(who);
                play(s,who,f);
                fitting(who);
            }
        }
        still(who);
        play(FURRY,who,0);
        game.day.fur_ticks[who] = 0;
    }

    // The Martian's skin cuts off his helmet, which is wider than Patrick's head.
    alone(PATRICK,OUTFIT_MARTIAN);
    float bands[9][2];
    for (int b = 0; b < 9; ++b) bands[b][0] = INFINITY, bands[b][1] = -INFINITY;
    for (int t = 0; t < 120; t += 8) {
        still(PATRICK);
        set_clock(t);
        reach_of(PATRICK,bands,10,9);
    }
    CHECK(bands[8][0] < -12 && bands[8][1] > 10);
}

// Standing around, with the arms and whatever they wear in motion.
static Reach idling(int who)
{
    Reach all = {INFINITY,INFINITY,-INFINITY,-INFINITY};
    for (int t = 0; t < 120; t += 8) {
        still(who);
        set_clock(t);
        grow(&all,fitting(who));
    }
    return all;
}

// Whatever an outfit adds is inside the shape, and the shape isn't much larger.
static void check_shapes(void)
{
    const float room = 3;
    stage();
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        int who = outfit_defs[i].who;
        alone(who,-1);
        Rectangle body = resident_box(&game,who);
        CHECK(equal(resident_shape(&game,who,body),body));
        CHECK(!resident_hit(&game,who,body,(Vector2){body.x-1,body.y+9},0));
        Reach usual = idling(who);
        change(who,i);
        Reach dressed = idling(who);
        for (int left = 0; left < 2; ++left) {
            game.walkers[who].left = left;
            Rectangle shape = resident_shape(&game,who,body);
            float x = body.x+body.width/2, y = body.y+body.height;
            float behind = left ? shape.x+shape.width-x : x-shape.x, ahead = left ? x-shape.x : shape.x+shape.width-x;
            float half = body.width/2, top = y-shape.y;
            CHECK(shape.y+shape.height == y || close_to(shape.y+shape.height,y,.01f));
            // The body's own box is a little narrower than some arms, also in the usual clothes.
            if (-dressed.left > -usual.left+room) CHECK(behind >= -dressed.left-room);
            if (dressed.right > usual.right+room) CHECK(ahead >= dressed.right-room);
            if (-dressed.top > -usual.top+room) CHECK(top >= -dressed.top-room);
            CHECK(behind <= fmaxf(half,-dressed.left)+room && ahead <= fmaxf(half,dressed.right)+room &&
                  top <= fmaxf(body.height,-dressed.top)+room);
            CHECK(equal(shape,resident_shape_facing(&game,who,body,left)));
        }
        game.walkers[who].left = false;
    }

    // The star is part of Patrick, the street behind it isn't.
    alone(PATRICK,OUTFIT_TREE);
    Rectangle b = resident_box(&game,PATRICK);
    Vector2 feet = {b.x+b.width/2,b.y+b.height};
    CHECK(resident_hit(&game,PATRICK,b,(Vector2){feet.x+2,feet.y-98},0));
    CHECK(!resident_hit(&game,PATRICK,b,(Vector2){feet.x+24,feet.y-98},0));
    CHECK(!resident_hit(&game,PATRICK,b,(Vector2){feet.x-24,feet.y-98},0));
    // Twice as high up at 200%
    look(corner.x-1,corner.y-1,ZOOM_MAX);
    b = resident_box(&game,PATRICK);
    CHECK(resident_hit(&game,PATRICK,b,(Vector2){b.x+b.width/2,b.y+b.height-196},0));

    alone(SPONGEBOB,OUTFIT_CUPID);
    b = resident_box(&game,SPONGEBOB);
    feet = (Vector2){b.x+b.width/2,b.y+b.height};
    for (int left = 0; left < 2; ++left) {
        game.walkers[SPONGEBOB].left = left;
        CHECK(resident_hit(&game,SPONGEBOB,b,(Vector2){feet.x-36,feet.y-55},0) == !left);
        CHECK(resident_hit(&game,SPONGEBOB,b,(Vector2){feet.x+36,feet.y-55},0) == left);
    }
}

// A scene with clothes of its own goes first.
static void check_scenes(void)
{
    stage();
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        if (outfit_defs[i].who != SQUIDWARD) continue;
        alone(SQUIDWARD,i);
        play(PAJAMAS,SQUIDWARD,30);
        CHECK(encounter_pajamas(&game) && resident_dress(&art,&game,SQUIDWARD).outfit == -1);
        Rectangle b = resident_box(&game,SQUIDWARD);
        CHECK(equal(resident_shape(&game,SQUIDWARD,b),b));
        game.panel = TASK_PANEL; // Nothing is painted over him there.
        CHECK(resident_dress(&art,&game,SQUIDWARD).outfit == i);
        game.panel = NO_PANEL;
        game.encounters = (Encounters){0};
        CHECK(resident_dress(&art,&game,SQUIDWARD).outfit == i);
    }

    // The head guard goes where the hat was.
    alone(SPONGEBOB,-1);
    play(KARATE,SPONGEBOB,25);
    Reach usual = fitting(SPONGEBOB);
    change(SPONGEBOB,OUTFIT_SANTA);
    Reach dressed = fitting(SPONGEBOB);
    CHECK(close_to(usual.top,dressed.top,1) && close_to(usual.left,dressed.left,1));
    still(SPONGEBOB);
    play(HELLO,SPONGEBOB,0);
    CHECK(fitting(SPONGEBOB).top < -75); // There it is again.

    // The builder is a drawing in the usual clothes. In bed the star is past his head.
    alone(PATRICK,OUTFIT_TREE);
    Rectangle b = resident_box(&game,PATRICK);
    CHECK(resident_shape(&game,PATRICK,b).height > b.height);
    play(BUILDING,PATRICK,0);
    CHECK(equal(resident_shape(&game,PATRICK,b),b));
    play(NAPPING,PATRICK,30);
    b = resident_box(&game,PATRICK);
    CHECK(encounter_napping(&game,PATRICK) && resident_shape(&game,PATRICK,b).width > 1.15f*b.width);
    play(FURRY,PATRICK,0);
    game.day.fur_ticks[PATRICK] = 0;

    // The rock over his head is a drawing too. In an outfit the preview is the model.
    alone(PATRICK,OUTFIT_TREE);
    game.panel = WORK_PANEL;
    game.worker = PATRICK;
    Reach lift = fitting(PREVIEW_JOB);
    CHECK(lift.top < -80 && close_to(lift.bottom,0,6));
    game.panel = NO_PANEL;
}

/* ---- panels and the other maps ------------------------------------------------- */

static void draw_all(void)
{
    if (game.panel != DESTINATION_PANEL && game.panel != TITLE_PANEL) draw_world();
    menus(&game,&art,true);
}

// With no room left on the map, rewards go to the bottom as faces.
static void draw_badges(void)
{
    draw_world();
    Ui ui = {&game,&art,true,true,{0}};
    Rectangle taken[] = {{0,0,VIEW_W,560},{0,560,515,160},{760,560,520,160}};
    activity_hud_avoiding(&ui,taken,3);
}

static const char *const page_names[] = {
    "work-bob","work-krabs","work-lift","work-stash","work-clarinet","work-spar","fish","outing",
    "talk-bob","talk-krabs","talk-happy","tasks","tasks-jellyfish","tasks-bakery","tasks-neighbors","level","passport","passport-2",
    "gifts","school-driving","school-complaint","school-trip","allowance","cookoff","city-dish","title",
    "hud-ready","hud-timers","hud-claims","fields","fields-hunt","fields-pair","lagoon-bob","lagoon-pat","lagoon-squid","lagoon-krabs",
    "ticki-card","ticki-bob","ticki-canoe","driving","complaint-class","construction"
};
enum { PAGE_COUNT = sizeof page_names/sizeof *page_names };

static void hire(int who, int phase, int ticks) { game.day.work[who] = (IndoorJob){phase,ticks}; }

static void page(int i, int tick)
{
    FirstDay *d = &game.day;
    const char *name = page_names[i];
    #define IS(text) (!strcmp(name,text))
    set_clock(4000+tick);
    for (int k = 0; k < RESIDENT_COUNT; ++k) stand(k,3,33-(k%6));
    look(14,24,100);
    d->larry_met = 1;
    d->kitchen.xp = 400000;
    if (!strncmp(name,"work-",5)) {
        game.panel = WORK_PANEL;
        game.worker = IS("work-bob") ? SPONGEBOB : IS("work-krabs") ? KRABS : IS("work-clarinet") ? SQUIDWARD :
                      IS("work-spar") ? SANDY : PATRICK;
        game.stash_preview = IS("work-stash");
        game.spar_preview = IS("work-spar");
    }
    if (IS("fish")) game.panel = FISH_PANEL, game.fisher = SPONGEBOB;
    if (IS("outing")) game.panel = OUTING_PANEL;
    if (!strncmp(name,"talk-",5)) {
        int who = IS("talk-krabs") ? KRABS : SPONGEBOB, face = IS("talk-happy") ? FACE_HAPPY : FACE_NORMAL;
        game.panel = TALK_PANEL;
        for (int scene = 0; scene < TALK_KAREN; ++scene)
            for (int k = 0; story_line(scene,k); ++k)
                if (story_line(scene,k)->who == who && story_line(scene,k)->face == face)
                    game.talk_scene = scene, game.talk_index = k;
    }
    if (!strncmp(name,"tasks",5)) {
        game.panel = TASK_PANEL;
        game.quest_page = IS("tasks") ? 1 : IS("tasks-jellyfish") ? 2 : IS("tasks-neighbors") ? 3 : 4;
    }
    if (IS("level")) game.panel = LEVEL_PANEL;
    if (IS("passport") || IS("passport-2")) game.panel = PASSPORT_PANEL, game.passport_level = IS("passport") ? 3 : 11;
    if (IS("gifts")) game.panel = PRODUCTION_PANEL, game.station = FLORIST, game.production_index = day_lot_index(d,FLOWER_LOT);
    if (!strncmp(name,"school-",7)) {
        game.panel = SCHOOL_PANEL;
        game.class_kind = IS("school-driving") ? DRIVING : IS("school-complaint") ? COMPLAINT : FIELD_TRIP;
        game.class_guests = 1<<PATRICK;
    }
    if (IS("allowance")) game.panel = ALLOWANCE_PANEL, game.allowance_start = game.clock.ticks;
    if (IS("cookoff")) game.panel = COOKOFF_PANEL;
    if (IS("city-dish")) {
        for (int k = 0; k < OUTFIT_WEARERS; ++k) d->wishes[k] = (Wish){.food=BURGER,.served=1};
        game.panel = CITY_PANEL;
        game.overview.tab = CITY_DEMAND;
        game.overview.dish = BURGER;
    }
    if (IS("title")) {
        game.panel = TITLE_PANEL;
        game.saves[0].state = SLOT_SAVED;
        game.saves[0].day = *d;
        snprintf(game.saves[0].day.name,sizeof game.saves[0].day.name,"Outfits");
        memset(game.saves[0].day.lots,-1,sizeof game.saves[0].day.lots);
    }
    if (IS("hud-ready")) {
        for (int k = 0; k < RESIDENT_COUNT; ++k) stand(k,14+k%3*.5f,28+k%2*.4f);
        look(14,28,ZOOM_MAX);
        hire(SPONGEBOB,WORK_READY,0); hire(KRABS,WORK_READY,0); hire(SQUIDWARD,WORK_READY,0); hire(PATRICK,WORK_READY,0);
    }
    if (IS("hud-timers")) {
        look(18,16,ZOOM_MIN);
        hire(SPONGEBOB,WORK_INSIDE,1000); hire(KRABS,WORK_INSIDE,2000); hire(SQUIDWARD,WORK_OUTSIDE,900); hire(PATRICK,WORK_OUTSIDE,3000);
    }
    if (IS("hud-claims")) {
        d->outing = (Outing){.kind=MOVIE_NIGHT,.ticks=0};
        d->moments = 1<<KRABS | 1<<SQUIDWARD;
    }
    if (!strncmp(name,"fields",6)) {
        destination_open(&game,MEADOW);
        if (IS("fields-hunt")) d->trips[0] = (FishingTrip){.members=1<<SPONGEBOB,.ticks=1000,.fields=1};
        if (IS("fields-pair")) d->trips[0] = (FishingTrip){.members=1<<SPONGEBOB|1<<PATRICK,.ticks=1000,.fields=1};
        if (IS("fields")) game.destination.mode = DEST_FISH;
    }
    if (!strncmp(name,"lagoon-",7)) {
        int who = IS("lagoon-bob") ? SPONGEBOB : IS("lagoon-pat") ? PATRICK : IS("lagoon-squid") ? SQUIDWARD : KRABS;
        d->lagoon = (LagoonTrip){.phase=LAGOON_STROLL,.ticks=1200,.visitor=who};
        destination_open(&game,LAGOON);
    }
    if (!strncmp(name,"ticki-",6)) {
        if (IS("ticki-bob")) d->tiki = (TikiTrip){.phase=TIKI_EXPLORE,.visitor=SPONGEBOB};
        if (IS("ticki-canoe")) d->tiki = (TikiTrip){.phase=TIKI_SING,.ticks=2000,.visitor=SQUIDWARD};
        destination_open(&game,TICKI);
        if (IS("ticki-card")) game.destination.mode = DEST_TIKI;
    }
    if (IS("driving") || IS("complaint-class")) {
        int kind = IS("driving") ? DRIVING : COMPLAINT;
        d->school = (SchoolJob){.kind=kind,.members=1<<PUFF|1<<(kind == DRIVING ? SPONGEBOB : SQUIDWARD),.ticks=5000};
        game.lesson_start = 3000;
        int at = day_lot_index(d,school_lot(kind));
        CHECK(at >= 0);
        look(game.town.objects[at].x+2,game.town.objects[at].y+2,ZOOM_MAX);
    }
    if (IS("construction")) {
        d->builder = GYM_LOT+1;
        d->construction[GYM_LOT] = 1000;
        game.panel = CONSTRUCTION_PANEL;
        game.construction_lot = GYM_LOT;
    }
    #undef IS
}

static void page_named(const char *name, int tick)
{
    int i = 0;
    while (i < PAGE_COUNT && strcmp(page_names[i],name)) ++i;
    CHECK(i < PAGE_COUNT);
    page(i,tick);
}

// Six of the places where they do something, in the pixels of the game.
static void scenes(const char *folder)
{
    enum { W = 640, H = 360, LABEL = 34, COUNT = 6 };
    static const struct { const char *title, *page; Scene scene; int who, frame, outfits[2]; Vector2 middle; } views[COUNT] = {
        {"Jellyfish Fields","fields-pair",0,0,40,{OUTFIT_SANTA,OUTFIT_TREE},{640,360}},
        {"Clarinet parade",NULL,PARADE,SQUIDWARD,17,{OUTFIT_TUXEDO,-1},{680,345}},
        {"Karate",NULL,KARATE,SPONGEBOB,25,{OUTFIT_ANCHOR,-1},{680,345}},
        {"Bubble ride",NULL,RIDER,PATRICK,62,{OUTFIT_CUPID,OUTFIT_MUMMY},{600,330}},
        {"Boating class","driving",0,0,40,{OUTFIT_SKELETON,-1},{690,300}},
        {"Pearl's allowance","allowance",0,0,60,{OUTFIT_NAVY,-1},{782,240}}
    };
    Image sheet = GenImageColor(3*W,2*(H+LABEL),(Color){18,60,74,255});
    for (int i = 0; i < COUNT; ++i) {
        stage();
        for (int k = 0; k < 2; ++k) if (views[i].outfits[k] >= 0) wear(views[i].outfits[k]);
        if (views[i].page) page_named(views[i].page,views[i].frame);
        else {
            play(views[i].scene,views[i].who,views[i].frame);
            Vector2 p = game.walkers[views[i].who].position;
            look(p.x-1.4f,p.y-1.8f,ZOOM_MAX);
        }
        if (!i) camera_zoom(&game.destination.views[MEADOW],1,(Vector2){640,300});
        Image image = shot_on(draw_all,BLACK);
        ImageDrawImageRec(&sheet,image,(Rectangle){views[i].middle.x-W/2,views[i].middle.y-H/2,W,H},
                          (Vector2){i%3*W,i/3*(H+LABEL)+LABEL},WHITE);
        UnloadImage(image);
        ImageDrawTextEx(&sheet,art.title,views[i].title,(Vector2){i%3*W+10,i/3*(H+LABEL)+4},27,1,WHITE);
    }
    keep(sheet,folder,"4-scenes");
}

static void panels(const char *folder, const char *only)
{
    static const int sets[2][4] = {
        {OUTFIT_SANTA,OUTFIT_TREE,OUTFIT_SQUIDWARD_SANTA,OUTFIT_NAVY},
        {OUTFIT_CUPID,OUTFIT_MARTIAN,OUTFIT_TUXEDO,OUTFIT_NAVY}
    };
    for (int set = 0; set < 3; ++set)
        for (int i = 0; i < PAGE_COUNT; ++i) {
            if (only && !strstr(only,page_names[i])) continue;
            stage();
            if (set < 2) for (int k = 0; k < 4; ++k) wear(sets[set][k]);
            page(i,40);
            Image image = shot_on(strcmp(page_names[i],"hud-ready") ? draw_all : draw_badges,BLACK);
            keep(image,folder,TextFormat("%s-%d",page_names[i],set));
        }
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    const char *mode = argc > 1 ? argv[1] : "";
    const bool review = argc == 3 && !strcmp(mode,"--sheets"), numbers = !strcmp(mode,"--measure");
    const bool open = argc >= 3 && !strcmp(mode,"--panels"), pictures = argc == 3 && !strcmp(mode,"--pictures");
    const bool moving = argc == 3 && !strcmp(mode,"--film");
    CHECK(argc == 1 || review || numbers || open || pictures || moving);
    if (argc == 1) check_rigs();
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Outfits");
    if (!IsWindowReady()) {
        fprintf(stderr,"No display: skipped the checks that look at pictures\n");
        return 77;
    }
    view = viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    if (argc == 1) {
        CHECK(nothing_read());
        check_loading();
        check_job_walks();
        check_pictures();
        check_poses();
        check_shapes();
        check_scenes();
    }
    if (review) sheets(argv[2]);
    if (numbers) measure();
    if (pictures) lineup(argv[2]), walks(argv[2]), scenes(argv[2]);
    if (moving) film(argv[2]);
    if (open) panels(argv[2],argc > 3 ? argv[3] : NULL);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return EXIT_SUCCESS;
}
