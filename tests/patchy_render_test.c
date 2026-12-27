/* Patchy's town, drawn by the player's own renderer (HEX-280).
 *
 *   patchy_render_test                    silent checks in a hidden window
 *   patchy_render_test --pictures FOLDER  review images
 *   patchy_render_test --map FILE         the whole town in one picture
 *   patchy_render_test --clip FOLDER      fifteen seconds on the streets at 30 fps
 *   patchy_render_test --time             frame times at each zoom
 *
 * No audio device and no save files. Without a display only the checks that need
 * no window run, and CTest reports the test as skipped. */
#include "editor.h"
#include "render/boardwalk.h"
#include "render/outfit_art.h"
#include "render/patchy.h"
#include "render/scenery.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Art art;
static Game game; // The player's own town, which only lends its sky and clock.
static Viewport view;

static void tick(int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        ++game.clock.ticks;
        patchy_stage(&game,(TownCamera){0});
    }
}

static TownCamera look(float x, float y, int zoom) { return (TownCamera){project(x,y),zoom}; }

// The same calls for either town.
static void draw(const Game *g)
{
    pose_actors(g,&art);
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    draw_landscape(g,&art);
    draw_boardwalk(g,boardwalk_state(g),&art);
    draw_scenery(g,&art);
    draw_town(g,&art);
    EndMode2D();
}

static Image shot_of(const Game *g)
{
    draw(g);
    Image image = LoadImageFromScreen();
    EndDrawing();
    CHECK(image.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return image;
}

static Image shot(TownCamera camera) { return shot_of(patchy_stage(&game,camera)); }

static void picture(const char *folder, const char *name, TownCamera camera, int sky)
{
    game.sky_ticks = sky;
    Image image = shot(camera);
    CHECK(ExportImage(image,TextFormat("%s/%s.png",folder,name)));
    UnloadImage(image);
}

enum { NOON = DAYLIGHT_TICKS/2, MIDNIGHT = (DAYLIGHT_TICKS+SKY_TICKS)/2 };

static void pictures(const char *folder)
{
    tick(40*SIM_HZ);
    picture(folder,"1-patchy-day",look(22,28,0),NOON);
    picture(folder,"2-patchy-night",look(22,28,0),MIDNIGHT);
    picture(folder,"3-street",look(24,30,2),NOON);
    picture(folder,"3b-carnival",look(4,40,2),NOON);
    picture(folder,"3c-winter",look(16,16,2),NOON);
    picture(folder,"3d-street-night",look(24,30,2),MIDNIGHT);
    picture(folder,"5-near",look(30,20,5),NOON);
    picture(folder,"5-near-night",look(30,20,5),MIDNIGHT);
    picture(folder,"6-pier-night",look(6,42,2),MIDNIGHT);
    picture(folder,"7-telescope",look(39,33,4),NOON);
}

// Tiles of the view side by side, each in its own frame.
static void whole_town(const char *file)
{
    tick(40*SIM_HZ);
    game.sky_ticks = NOON;
    const int zoom = 2;
    const Vector2 lo = {project(0,patchy_town.height).x-120,project(0,0).y-320};
    const Vector2 hi = {project(patchy_town.width,0).x+120,project(patchy_town.width,patchy_town.height).y+80};
    Image map = GenImageColor((int)(hi.x-lo.x),(int)(hi.y-lo.y),BLACK);
    for (float y = lo.y; y < hi.y; y += VIEW_H)
        for (float x = lo.x; x < hi.x; x += VIEW_W) {
            Image part = shot((TownCamera){{x+VIEW_W/2,y+VIEW_H/2},zoom});
            for (int row = 0; row < part.height && row+(int)(y-lo.y) < map.height; ++row) {
                const int left = (int)(x-lo.x), wide = map.width-left < part.width ? map.width-left : part.width;
                memcpy((Color *)map.data+(size_t)(row+(int)(y-lo.y))*map.width+left,(Color *)part.data+(size_t)row*part.width,
                       (size_t)wide*sizeof(Color));
            }
            UnloadImage(part);
        }
    CHECK(ExportImage(map,file));
    UnloadImage(map);
}

static void clip(const char *folder)
{
    tick(40*SIM_HZ);
    game.sky_ticks = NOON;
    for (int i = 0; i < 15*SIM_HZ; ++i) {
        tick(1);
        Image image = shot(look(9+.02f*i,37-.01f*i,2));
        CHECK(ExportImage(image,TextFormat("%s/%03d.png",folder,i)));
        UnloadImage(image);
    }
}

static void timings(void)
{
    for (int night = 0; night < 2; ++night)
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; zoom += zoom < 2 ? 2 : 3) {
            game.sky_ticks = night ? MIDNIGHT : NOON;
            enum { FRAMES = 200 };
            double spent = 0;
            for (int i = 0; i < FRAMES+20; ++i) {
                tick(1);
                double from = GetTime();
                draw(patchy_stage(&game,look(22,28,zoom)));
                EndDrawing();
                RL_FREE(rlReadScreenPixels(1,1)); // Wait for the graphics card.
                if (i >= 20) spent += GetTime()-from;
            }
            printf("%s, zoom %3.0f%%: %.2f ms a frame\n",night ? "night" : "day  ",100*zoom_scale(zoom),1000*spent/FRAMES);
        }
}

/* ---- checks ------------------------------------------------------------------- */

static bool taken(int x, int y)
{
    for (int i = 0; i < patchy_town.thing_count; ++i) {
        const PatchyThing *t = &patchy_town.things[i];
        if (x >= t->x && x < t->x+t->w && y >= t->y && y < t->y+t->h) return true;
    }
    return false;
}

static char ground(int x, int y)
{
    CHECK(x >= 0 && y >= 0 && x < patchy_town.width && y < patchy_town.height);
    return patchy_town.ground[y][x];
}

static void table(void)
{
    const PatchyTown *town = &patchy_town;
    CHECK(town->width <= PATCHY_SIDE && town->height <= PATCHY_SIDE);
    CHECK(town->thing_count >= 224 && town->thing_count <= PATCHY_THINGS);
    CHECK(town->walker_count == 20 && town->chest_count == 12);
    for (int y = 0; y < town->height; ++y) {
        CHECK((int)strlen(town->ground[y]) == town->width);
        CHECK(strspn(town->ground[y]," .#=") == (size_t)town->width);
    }
    static bool used[PATCHY_SIDE][PATCHY_SIDE];
    for (int i = 0; i < town->thing_count; ++i) {
        const PatchyThing *t = &town->things[i];
        CHECK(t->name && *t->name);
        CHECK(t->kind == PATCHY_PICTURE ? t->picture >= 0 && t->picture < town->picture_count :
              t->kind == PATCHY_RIDE ? t->picture >= 0 && t->picture < RIDE_KINDS : (unsigned)t->kind < KIND_COUNT);
        if (t->kind == PATCHY_RIDE) CHECK(t->w == ride_lot(t->picture,t->flipped).w && t->h == ride_lot(t->picture,t->flipped).h);
        for (int y = t->y; y < t->y+t->h; ++y)
            for (int x = t->x; x < t->x+t->w; ++x) {
                // Nothing stands in anything else, but for a telescope on the statue's lot.
                CHECK(ground(x,y) != ' ' && (!used[y][x] || !strcmp(t->name,"Pirate Telescope")));
                used[y][x] = true;
            }
    }
    for (int i = 0; i < town->picture_count; ++i) {
        const PatchyPicture *p = &town->pictures[i];
        CHECK(p->x >= 2 && p->y >= 2 && p->w > 0 && p->h > 0 && p->width > 5 && p->anchor > .3f && p->anchor <= 1);
        CHECK(p->shadow >= 0 && p->shadow < .5f && fabsf(p->foot) < .5f);
    }
    for (int i = 0; i < town->walker_count; ++i) {
        const PatchyWalker w = town->walkers[i];
        CHECK((unsigned)w.who < RESIDENT_COUNT && ground(w.start.x,w.start.y) == '#' && !taken(w.start.x,w.start.y));
        for (int j = 0; j < i; ++j) CHECK(town->walkers[j].who != w.who);
    }
    for (int i = 0; i < town->chest_count; ++i)
        CHECK(ground(town->chests[i].x,town->chests[i].y) == '.' && !taken(town->chests[i].x,town->chests[i].y));
}

// Half an hour in the streets: nobody jumps, leaves the road, stands in a
// building or stops for good, and hardly ever do two share a spot.
static void strolls(void)
{
    const int count = patchy_town.walker_count;
    static Vector2 last[PATCHY_WALKERS];
    int still[PATCHY_WALKERS] = {0}, longest = 0;
    long meetings = 0;
    const Game *stage = patchy_stage(&game,(TownCamera){0});
    for (int i = 0; i < count; ++i) last[i] = stage->walkers[patchy_town.walkers[i].who].position;
    float farthest[PATCHY_WALKERS] = {0};
    for (int n = 0; n < 1800*SIM_HZ; ++n) {
        tick(1);
        for (int i = 0; i < count; ++i) {
            const Vector2 p = stage->walkers[patchy_town.walkers[i].who].position;
            const float step = hypotf(p.x-last[i].x,p.y-last[i].y);
            CHECK(step < .1f);
            still[i] = step ? 0 : still[i]+1;
            longest = still[i] > longest ? still[i] : longest;
            const int cells[4][2] = {{(int)floorf(p.x),(int)floorf(p.y)},{(int)ceilf(p.x),(int)ceilf(p.y)}};
            for (int k = 0; k < 2; ++k) CHECK(ground(cells[k][0],cells[k][1]) == '#' && !taken(cells[k][0],cells[k][1]));
            const Cell home = patchy_town.walkers[i].start;
            farthest[i] = fmaxf(farthest[i],hypotf(p.x-home.x,p.y-home.y));
            for (int j = 0; j < i; ++j) {
                const Vector2 q = stage->walkers[patchy_town.walkers[j].who].position;
                meetings += hypotf(p.x-q.x,p.y-q.y) < .5f;
            }
            last[i] = p;
        }
    }
    CHECK(longest < 20*SIM_HZ && meetings < 1800);
    for (int i = 0; i < count; ++i) CHECK(farthest[i] > 6);
}

// A visit only reads the player's town, however long the last one is ago.
static void own_town(void)
{
    static Game before;
    game.clock.ticks += 86400ull*SIM_HZ;
    memcpy(&before,&game,sizeof game);
    const Game *stage = patchy_stage(&game,look(20,20,2));
    CHECK(stage != &game && stage->elsewhere == &patchy_town && stage->camera.zoom == 2);
    CHECK(!memcmp(&before,&game,sizeof game));
}

static void same_picture(Image a, Image b)
{
    CHECK(a.width == b.width && a.height == b.height);
    CHECK(!memcmp(a.data,b.data,(size_t)a.width*a.height*sizeof(Color)));
}

// Neither the invitation nor the crossing can wait for the first visit to load.
static void before_visit(void)
{
    CHECK(!art.patchy.id && art.ui[UI_PATCHY_SPLASH].id && art.ui[UI_PATCHY_BUTTON].id);
    CHECK(art.ui[UI_PATCHY_SPLASH].width == 1024 && art.ui[UI_PATCHY_SPLASH].height == 768);
    CHECK(art.ui[UI_PATCHY_EXCITED].id && art.ui[UI_POTTY_EXCITED].id && art.ui[UI_POTTY_BORED].id);
    BeginDrawing();
    ClearBackground(BLACK);
    draw_patchy_crossing(&art);
    rlDrawRenderBatchActive();
    Image splash = LoadImageFromScreen();
    draw_patchy_button(&art,(Vector2){100,100},46);
    for (int i = 0; i < PATCHY_FACES; ++i)
        draw_patchy_speaker(&art,i,(Rectangle){200+200*i,20,192,192});
    rlDrawRenderBatchActive();
    Image with_cast = LoadImageFromScreen();
    EndDrawing();
    int changed[PATCHY_FACES+1] = {0};
    for (int y = 0; y < 220; ++y)
        for (int x = 0; x < 200*(PATCHY_FACES+1); ++x) {
            const int pos = y*splash.width+x;
            if (memcmp((Color *)splash.data+pos,(Color *)with_cast.data+pos,sizeof(Color))) ++changed[x/200];
        }
    for (int i = 0; i <= PATCHY_FACES; ++i) CHECK(changed[i] > 3000);
    const Color edge = GetImageColor(splash,0,splash.height-1);
    CHECK(edge.b > 80 && edge.g < 150); // The purple border, clear of the white padding.
    UnloadImage(splash);
    UnloadImage(with_cast);
}

// The two towns share the planks, the sheet of figures and the light mask.
static void back_home(void)
{
    game.mode = STORY;
    day_init(&game.day);
    CHECK(day_town(&game.day,&game.town) && day_build(&game.day,&game.town,(Object){PINEAPPLE,11,22}));
    CHECK(outfit_earn(&game.day,OUTFIT_ABRASIVE) && outfit_wear(&game.day,SPONGEBOB,OUTFIT_ABRASIVE));
    story_neighbors(&game);
    game.camera = look(18,18,2);
    for (int night = 0; night < 2; ++night) {
        game.sky_ticks = night ? MIDNIGHT : NOON;
        Image own = shot_of(&game);
        Texture2D portrait = resident_picture(&art,&game.day,SPONGEBOB,FACE_NORMAL);
        CHECK(portrait.id && portrait.id != art.people[SPONGEBOB].id);
        Image there = shot(look(4,40,2)), again = shot(look(4,40,2));
        const Game *stage = patchy_stage(&game,look(4,40,2));
        CHECK(resident_dress(&art,stage,SPONGEBOB).outfit == -1);
        CHECK(resident_picture(&art,&stage->day,SPONGEBOB,FACE_NORMAL).id == art.people[SPONGEBOB].id);
        Image after = shot_of(&game);
        CHECK(resident_dress(&art,&game,SPONGEBOB).outfit == OUTFIT_ABRASIVE);
        CHECK(resident_picture(&art,&game.day,SPONGEBOB,FACE_NORMAL).id == portrait.id);
        same_picture(own,after);
        same_picture(there,again);
        long other = 0;
        for (int i = 0; i < own.width*own.height; ++i)
            other += memcmp((Color *)own.data+i,(Color *)there.data+i,sizeof(Color)) != 0;
        CHECK(other > own.width*own.height/2);
        UnloadImage(own);
        UnloadImage(there);
        UnloadImage(again);
        UnloadImage(after);
    }
}

// Everything can be pointed at somewhere, and only where it is.
static void pointing(void)
{
    int front = 0;
    for (int i = 0; i < patchy_town.thing_count; ++i) {
        const PatchyThing *t = &patchy_town.things[i];
        const Game *stage = patchy_stage(&game,look(t->x+t->w*.5f,t->y+t->h*.5f,ZOOM_MAX));
        bool seen = false;
        for (int y = -150; y <= 40 && !seen; y += 5)
            for (int x = -60; x <= 60 && !seen; x += 5)
                seen = patchy_pick(stage,&art,(Vector2){VIEW_W/2+x,VIEW_H/2+y}) == t;
        if (seen) ++front;
        else {
            const Vector2 p = cell_screen(stage->camera,t->x,t->y);
            Vector2 point = {p.x,p.y-26};
            const PatchyThing *over = patchy_pick(stage,&art,point);
            CHECK(!strcmp(t->name,"Ship In Bottle") && over && over->kind == HOSPITAL);
            CHECK(patchy_pick_after(stage,&art,point,over) == t);
        }
    }
    CHECK(front >= patchy_town.thing_count-1);
    printf("Names: %d in front, %d behind.\n",front,patchy_town.thing_count-front);
    const Game *pier = patchy_stage(&game,look(4,40,ZOOM_HOME));
    const PatchyThing *roof = patchy_pick(pier,&art,(Vector2){591,138});
    CHECK(roof && !strcmp(roof->name,"Fun House"));
    const Game *stage = patchy_stage(&game,look(-20,-20,2));
    CHECK(!patchy_pick(stage,&art,(Vector2){VIEW_W/2,VIEW_H/2}));
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    const char *mode = argc > 1 ? argv[1] : "";
    const bool review = argc == 3 && !strcmp(mode,"--pictures"), map = argc == 3 && !strcmp(mode,"--map");
    const bool film = argc == 3 && !strcmp(mode,"--clip"), time = argc == 2 && !strcmp(mode,"--time");
    CHECK(argc == 1 || review || map || film || time);
    game_init(&game);
    if (argc == 1) {
        table();
        strolls();
        own_town();
    }
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Patchy");
    if (!IsWindowReady()) {
        fprintf(stderr,"No display: skipped the checks that look at pictures\n");
        return 77;
    }
    view = viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    if (argc == 1) before_visit();
    CHECK(!art.patchy.id && patchy_load(&art) && art.patchy.id && patchy_load(&art));
    if (review) pictures(argv[2]);
    else if (map) whole_town(argv[2]);
    else if (film) clip(argv[2]);
    else if (time) timings();
    else {
        pointing();
        back_home();
        patchy_unload(&art); // Without its pictures the town is merely emptier.
        CHECK(!art.patchy.id && !art.patchy_bits);
        UnloadImage(shot(look(20,20,2)));
    }
    art_unload(&art);
    CloseWindow();
    return EXIT_SUCCESS;
}
