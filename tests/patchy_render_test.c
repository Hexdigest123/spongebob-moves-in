/* Patchy's town, drawn by the player's own renderer (HEX-280).
 *
 *   patchy_render_test                    silent checks in a hidden window
 *   patchy_render_test --pictures FOLDER  review images
 *   patchy_render_test --map FILE         the whole town in one picture
 *   patchy_render_test --clip FOLDER      fifteen seconds on the streets at 30 fps
 *   patchy_render_test --pier FOLDER      the six rides in daylight and after dark
 *   patchy_render_test --pan FOLDER       fifteen seconds on the pier at 30 fps
 *   patchy_render_test --time             frame times at each zoom
 *
 * No audio device and no save files. Without a display only the checks that need
 * no window run, and CTest reports the test as skipped. */
#include "editor.h"
#include "core/patchy.h"
#include "core/patchy_map.h"
#include "patchy_visit.h"
#include "render/boardwalk.h"
#include "render/carnival.h"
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
    if (g->elsewhere) draw_patchy(g,&art);
    else {
        draw_landscape(g,&art);
        draw_boardwalk(g,boardwalk_state(g),&art);
        draw_scenery(g,&art);
        draw_town(g,&art);
    }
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

static float ease(float t)
{
    t = fminf(1,fmaxf(0,t));
    return t*t*(3-2*t);
}

static void pier_pictures(const char *folder)
{
    tick(200);
    const TownCamera wide = {{-1112,546},3};
    picture(folder,"day",wide,NOON+140*SIM_HZ);
    picture(folder,"night",wide,MIDNIGHT);
    picture(folder,"detail",look(0,29,5),NOON);
    picture(folder,"lamps",look(0,29,5),MIDNIGHT);
    picture(folder,"street",look(2,36,2),NOON);
    picture(folder,"wide",look(5,34,0),MIDNIGHT);
}

static void pier_pan(const char *folder)
{
    tick(160);
    for (int i = 0; i < 15*SIM_HZ; ++i) {
        tick(1);
        float t = i/(float)SIM_HZ;
        // Start on the wheel, open out to all six, finish by the rainbow.
        float left = 1-ease(t/6), right = ease((t-8)/7);
        TownCamera camera = {{-1112-157*left+186*right,546+64*left-78*right},3};
        float z = 1+.46f*left+.60f*right;
        view = (Viewport){(1-z)*VIEW_W/2,(1-z)*VIEW_H/2,z,VIEW_W,VIEW_H};
        game.sky_ticks = DAYLIGHT_TICKS+(int)(SIM_HZ*(90*ease((t-4)/8)-45));
        Image frame = shot(camera);
        CHECK(ExportImage(frame,TextFormat("%s/%03d.png",folder,i)));
        UnloadImage(frame);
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
    CHECK(town->thing_count == 228 && town->thing_count <= PATCHY_THINGS);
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

static const int moving[] = {THE_MITTEN,SAUCER_RIDE,MERRY_GO_ROUND,HEART_A_WHIRL};
enum { MODELS = sizeof moving/sizeof *moving, ON_PIER = MODELS+RIDE_KINDS };
static const TownCamera pier_view = {{-1112,546},3};

static Image model(int i)
{
    Texture2D texture = i < MODELS ? art.objects[moving[i]] : art.cast->ride_sheet[i-MODELS].texture;
    Image img = LoadImageFromTexture(texture);
    CHECK(img.data && img.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return img;
}

static int changed(Image a, Image b)
{
    CHECK(a.width == b.width && a.height == b.height);
    int total = 0;
    for (int i = 0; i < a.width*a.height; ++i) {
        Color p = ((Color *)a.data)[i], q = ((Color *)b.data)[i];
        total += abs(p.r-q.r)+abs(p.g-q.g)+abs(p.b-q.b)+abs(p.a-q.a) > 40;
    }
    return total;
}

// Pose the real visit with an empty Town. Frame zero from the loading pass
// would look plausible in a still even if the visibility scan missed every ride.
static void pier_motion(void)
{
    Image start[ON_PIER], next[ON_PIER];
    for (int fast = 0; fast <= 1; ++fast) {
        game.fast = fast;
        game.clock = (SimClock){.ticks=200};
        const Game *stage = patchy_stage(&game,pier_view);
        CHECK(!stage->town.count && !stage->city && stage->elsewhere == &patchy_town);
        pose_actors(stage,&art);
        for (int i = 0; i < ON_PIER; ++i) {
            Image still = model(i);
            if (!fast) start[i] = still;
            else {
                same_picture(start[i],still);
                UnloadImage(still);
            }
        }
        CHECK(sim_advance(&game.clock,.1,true) == 0 && game.clock.ticks == 200);
        for (int j = 0; j < 13; ++j) CHECK(sim_advance(&game.clock,1.0/SIM_HZ,false) == 1);
        CHECK(!sim_advance(&game.clock,.5/SIM_HZ,false));
        pose_actors(patchy_stage(&game,pier_view),&art);
        for (int i = 0; i < ON_PIER; ++i) {
            Image after = model(i);
            CHECK(changed(start[i],after) > 100);
            if (!fast) next[i] = after;
            else {
                same_picture(next[i],after);
                UnloadImage(after);
                UnloadImage(start[i]);
                UnloadImage(next[i]);
            }
        }
    }
    game.fast = false;
}

// Sample away from antialiased edges. Even inside the loop's click mask,
// a clear space can reveal a different attraction behind the moving one.
static void pier_pixels(const Game *stage, HomeSprite s, Image sheet)
{
    int ink = 0, clear = 0, gaps = 0;
    const Image sweep = art.masks[s.thing->kind];
    for (int y = 8; y < sheet.height-8; y += 17)
        for (int x = 8; x < sheet.width-8; x += 17) {
            int solid = 0;
            for (int dy = -4; dy <= 4; dy += 2)
                for (int dx = -4; dx <= 4; dx += 2)
                    solid += GetImageColor(sheet,x+dx,y+dy).a > 128;
            if (solid && solid != 25) continue;
            float u = (x+.5f)/sheet.width, v = (y+.5f)/sheet.height;
            Vector2 point = {s.box.x+u*s.box.width,s.box.y+v*s.box.height};
            CHECK(home_sprite_hit(stage,&art,s,point) == (solid > 0));
            if (solid) ++ink;
            else {
                ++clear;
                CHECK(patchy_pick(stage,&art,point) != s.thing);
                gaps += GetImageColor(sweep,(int)(u*sweep.width),(int)(v*sweep.height)).a > 128;
            }
        }
    CHECK(ink > 20 && clear > 20);
    if (s.thing->kind != MERRY_GO_ROUND) CHECK(gaps > 10);
}

static void pier_lighting(void)
{
    game.clock = (SimClock){.ticks=200};
    game.sky_ticks = NOON;
    const Game *stage = patchy_stage(&game,pier_view);
    Image day = shot_of(stage);
    HomeView homes = visible_homes(stage,&art,view_bounds());
    static Shadows shadows;
    plan_shadows(&shadows,stage,&art);
    int live = 0;
    for (size_t j = 0; j < homes.count; ++j) {
        HomeSprite s = homes.items[j];
        if (j) CHECK(s.depth >= homes.items[j-1].depth);
        if (!s.thing || !carnival_live(s.thing->kind)) continue;
        const PatchyThing *t = s.thing;
        Vector2 foot = cell_screen(stage->camera,t->x+(t->w-1)*.5,t->y+(t->h-1)*.5);
        CHECK(fabsf(s.box.x+home_sprite_across(stage,s)*s.box.width-foot.x) < .01f);
        int casts = 0;
        for (int n = 0; n < shadows.count; ++n) {
            const CastShadow *c = &shadows.casts[n];
            if (c->kind != t->kind) continue;
            CHECK(c->length > 0 && c->opacity > 0 && hypotf(foot.x-c->foot.x,foot.y-c->foot.y) < .01f);
            ++casts;
        }
        CHECK(casts == 1);
        Image sheet = LoadImageFromTexture(art.objects[t->kind]);
        pier_pixels(stage,s,sheet);
        UnloadImage(sheet);
        ++live;
    }
    CHECK(live == MODELS);
    free_home_view(homes);
    game.sky_ticks = MIDNIGHT;
    Image night = shot(pier_view);
    for (int i = 0; i < MODELS; ++i) {
        int k = moving[i];
        Texture2D saved = art.glass[k];
        art.glass[k] = (Texture2D){0};
        Image dark = shot(pier_view);
        CHECK(changed(night,dark) > 50);
        UnloadImage(dark);
        game.sky_ticks = NOON;
        Image unlit = shot(pier_view);
        same_picture(day,unlit);
        UnloadImage(unlit);
        art.glass[k] = saved;
        game.sky_ticks = MIDNIGHT;
    }
    UnloadImage(day);
    UnloadImage(night);
}

static void visit_pier(void)
{
    game_init(&game);
    for (int k = TICKET_BOOTH; carnival_kind(k); ++k) {
        editor_action(&game,(Action){ACT_PICK,k});
        CHECK(game.tool != PLACE);
    }
    game.mode = STORY;
    day_init(&game.day);
    game.day.kitchen.coins = 500;
    CHECK(day_expand(&game.day,1) && day_town(&game.day,&game.town));
    story_neighbors(&game);
    patchy_step(&game,2*SIM_HZ);
    editor_action(&game,(Action){ACT_TALK_SKIP,0});
    editor_action(&game,(Action){ACT_PATCHY,0});
    patchy_step(&game,3*SIM_HZ/2);
    editor_action(&game,(Action){ACT_TALK_SKIP,0});
    CHECK(game.panel == PATCHY_PANEL && game.visit.phase == VISIT_THERE && !game.visit.line);
    TownCamera home = game.camera;
    game.clock.ticks = 200;
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
        game.visit.camera = look(2,31,zoom);
        const Game *stage = patchy_stage(&game,game.visit.camera);
        HomeView homes = visible_homes(stage,&art,view_bounds());
        int names = 0;
        for (size_t j = 0; j < homes.count; ++j) {
            HomeSprite s = homes.items[j];
            if (!s.thing || !carnival_live(s.thing->kind)) continue;
            int index = (int)(s.thing-patchy_town.things);
            bool found = false;
            for (int y = 2; y <= 9 && !found; ++y)
                for (int x = 1; x <= 9 && !found; ++x) {
                    game.pointer = (Vector2){s.box.x+s.box.width*x/10,s.box.y+s.box.height*y/10};
                    if (!in_view(game.pointer)) continue;
                    Action pick = menus(&game,&art,false);
                    if (pick.type != ACT_PATCHY_THING || pick.value != index) continue;
                    editor_action(&game,pick);
                    CHECK(game.visit.thing == index+1 && !game.visit.walker);
                    found = true;
                }
            names += found;
        }
        free_home_view(homes);
        CHECK(names == MODELS);
    }
    // Exercise all twelve real locations through the visit's menu and claim path.
    editor_action(&game,(Action){ACT_PATCHY_GROUND,0});
    unsigned seen = 0;
    for (int date = 20261201; date <= 20261228; ++date) {
        game.local_date = date;
        for (int i = 0; i < PATCHY_CHESTS; ++i) {
            Cell c = patchy_chest_cell(&patchy_town,date,i);
            for (int j = 0; j < patchy_town.chest_count; ++j)
                if (patchy_town.chests[j].x == c.x && patchy_town.chests[j].y == c.y) seen |= 1u<<j;
            game.visit.camera = look(c.x,c.y,i == 0 ? ZOOM_MIN : i == 1 ? ZOOM_HOME : ZOOM_MAX);
            patchy_camera(&game,(Vector2){0},0,game.pointer);
            game.pointer = cell_screen(game.visit.camera,c.x,c.y);
            game.pointer.y -= 14.4f*zoom_scale(game.visit.camera.zoom);
            game.message_time = 0;
            Action open = menus(&game,&art,false);
            CHECK(open.type == ACT_PATCHY_CHEST && open.value == i);
            int coins = game.day.kitchen.coins+patchy_reward(date,i).coins;
            editor_action(&game,open);
            patchy_step(&game,2*SIM_HZ);
            editor_action(&game,open);
            CHECK(game.day.kitchen.coins == coins && !game.visit.opening);
        }
        CHECK(!patchy_chests(&game.day,date));
    }
    CHECK(seen == 0xfff && !memcmp(&home,&game.camera,sizeof home));
    game_init(&game);
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    const char *mode = argc > 1 ? argv[1] : "";
    const bool review = argc == 3 && !strcmp(mode,"--pictures"), map = argc == 3 && !strcmp(mode,"--map");
    const bool film = argc == 3 && !strcmp(mode,"--clip"), time = argc == 2 && !strcmp(mode,"--time");
    const bool pier = argc == 3 && !strcmp(mode,"--pier"), pan = argc == 3 && !strcmp(mode,"--pan");
    CHECK(argc == 1 || review || map || film || time || pier || pan);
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
    else if (pier) pier_pictures(argv[2]);
    else if (pan) pier_pan(argv[2]);
    else if (time) timings();
    else {
        pointing();
        pier_motion();
        pier_lighting();
        visit_pier();
        back_home();
        patchy_unload(&art); // Without its pictures the town is merely emptier.
        CHECK(!art.patchy.id && !art.patchy_bits);
        UnloadImage(shot(look(20,20,2)));
    }
    art_unload(&art);
    CloseWindow();
    return EXIT_SUCCESS;
}
