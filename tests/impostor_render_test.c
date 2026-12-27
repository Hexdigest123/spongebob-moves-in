/* HEX-791: the visitor is only called to the street here.
 * Run without arguments for CTest, --pictures DIR for stills or --clip DIR
 * for a silent sequence at SIM_HZ. All three use a hidden window. */
#include "editor.h"
#include "core/elapsed.h"
#include "render/boardwalk.h"
#include "render/impostor.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); exit(1); } } while (0)

static Art art;
static Game game;
static Impostor bot;
enum { MIDDAY = 300*SIM_HZ, DUSK = 614*SIM_HZ, NIGHT = 750*SIM_HZ };

// Along and across the paved boulevard, in half tiles.
static Vector2 street(float along, float depth)
{
    return (Vector2){22+(depth+along)*.5f,22+(depth-along)*.5f};
}

static void decorate(int kind, int along, int depth)
{
    Vector2 p = street(along,depth);
    CHECK(p.x == floorf(p.x) && p.y == floorf(p.y));
    Object o = {kind,(int)p.x,(int)p.y};
    if (!town_place(&game.town,footprints,o,-1)) {
        fprintf(stderr,"Blocked %s at (%d,%d)\n",catalog[kind].name,o.x,o.y);
        exit(1);
    }
    if (kind == STREET_LIGHT) {
        int i = game.town.count-1;
        game.town.light_mode[i] = 1;
        game.town.flipped[i] = along < 0;
    }
}

static void stage(void)
{
    game_init(&game);
    game.mode = STORY;
    game.bubbles = false;
    game.walk_seed = 1357;
    FirstDay *d = &game.day;
    day_init(d);
    d->sectors = 0xffff;
    game.city = city_import(d,11);
    CHECK(game.city && city_attach(game.city,d));
    d->lots[PINEAPPLE_LOT] = (Cell){15,20};
    d->opening[2] = (Cell){30,5};
    for (int i = 3; i < DAY_OPENING; ++i) d->opening[i].x += 9;
    CHECK(day_town(d,&game.town));
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            bool paved = abs(x+y-44) <= 2 && abs(x-y) <= 15;
            int bit = y*TOWN_SIZE+x;
            if (game.town.paths[y][x] != paved) d->paving[bit/8] ^= (unsigned char)(1u << (bit%8));
        }
    CHECK(day_town(d,&game.town));
    story_neighbors(&game);
    game.gary.visible = false;
    for (int i = 0; i < RESIDENT_COUNT; ++i) game.walkers[i].position = (Vector2){5,5};
    CHECK(resident_outside(&game,SPONGEBOB));
    CHECK(outfit_earn(d,OUTFIT_SANTA));
    game.winter = (Winter){.snow=true,.flurry=1};
    game.camera = (TownCamera){project(21,21),ZOOM_MAX};
    static const int pieces[][3] = {
        {MOAI,6,-8}, {ROCK_HOME,-10,-8}, {HOLIDAY_TREE,0,-8},
        {GIFT_STACK_3,-2,-10}, {GIFT_STACK_2,2,-10},
        {GARLAND_POLE,-7,-3}, {GARLAND_POLE,7,-3},
        {HOLIDAY_TREE,-9,-3}, {HOLIDAY_TREE,9,-3},
        {STREET_LIGHT,-3,-3}, {STREET_LIGHT,3,-3},
        {LAWN_REINDEER,-5,-3}, {SNOW_SNORKELER,5,-3},
        {WINTER_PLANT_5,-1,-7}, {WINTER_PLANT_5,1,-7},
        {CANDY_ARCH,-8,4}, {SNOW_GLOBE,8,4},
        {HOLIDAY_TREE,-6,6}, {HOLIDAY_TREE,6,6},
        {GIFT_STACK_2,-4,6}, {GIFT_STACK_3,4,6},
        {WINTER_PLANT_2,-2,6}, {WINTER_PLANT_2,2,6},
        {GARLAND_POLE,-5,5}, {GARLAND_POLE,5,5}
    };
    for (size_t i = 0; i < sizeof pieces/sizeof *pieces; ++i)
        decorate(pieces[i][0],pieces[i][1],pieces[i][2]);
    art.impostor = &bot;
}

static void scene(bool night)
{
    game.sky_ticks = night ? DUSK : MIDDAY;
    outfit_wear(&game.day,SPONGEBOB,night ? OUTFIT_SANTA : -1);
}

static void pair(float along, float depth, bool left, MechaClip clip, float frame, float weight)
{
    bot.position = street(along,depth);
    bot.left = left;
    impostor_pose(&bot,&art,clip,frame,weight);
    Walker *real = &game.walkers[SPONGEBOB];
    real->position = street(-along,-depth);
    real->cell = (Cell){(int)roundf(real->position.x),(int)roundf(real->position.y)};
    real->left = !left;
    game.gait[SPONGEBOB] = (Gait){.distance=frame*.42f,.weight=clip == MECHA_WALK ? weight : 0};
}

static Image picture(float lens, bool portrait, Texture2D loaf)
{
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(BLACK);
    Vector2 center = {VIEW_W*.5f,VIEW_H*.5f};
    BeginMode2D((Camera2D){.target=center,.offset=center,.zoom=lens});
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    if (loaf.id) {
        // Optional review prop only. Rest it across the tips of the open claw.
        Vector2 p = impostor_point(&bot,game.camera,bot.hand);
        float z = zoom_scale(game.camera.zoom), w = 17*z, h = w*loaf.height/loaf.width;
        DrawTexturePro(loaf,(Rectangle){0,0,loaf.width,loaf.height},
                       (Rectangle){p.x+5*z-w*.5f,p.y+2*z-h,w,h},(Vector2){0},0,WHITE);
    }
    EndMode2D();
    if (portrait) {
        float w = 192.f*bot.portrait.width/bot.portrait.height;
        DrawTexturePro(bot.portrait,(Rectangle){0,0,bot.portrait.width,bot.portrait.height},
                       (Rectangle){170-w*.5f,459,w,192},(Vector2){0},0,WHITE);
        rlDrawRenderBatchActive();
    }
    Image img = LoadImageFromScreen();
    EndDrawing();
    CHECK(img.width == VIEW_W && img.height == VIEW_H && img.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return img;
}

static void save(Image img, const char *dir, const char *name)
{
    char path[1024];
    snprintf(path,sizeof path,"%s/%s.png",dir,name);
    CHECK(ExportImage(img,path));
    UnloadImage(img);
}

static Image shot(float lens) { return picture(lens,false,(Texture2D){0}); }

static float ramp(float tick, float start, float stop)
{
    float t = fminf(1,fmaxf(0,(tick-start)/(stop-start)));
    return t*t*(3-2*t);
}

// Two continuous takes. Meet, stop in recognition, then pass on opposite
// sides of the street. The camera moves independently of both gaits.
enum { TAKE = 10*SIM_HZ };
static float crossing(bool evening)
{
    float t = (float)(game.clock.ticks%TAKE)+(float)game.clock.remainder;
    float side = evening ? -1 : 1;
    float walk = fminf(t,84)+fmaxf(0,fminf(264,t)-144);
    float along = side*(walk-141)/32;
    float depth = side*(.32f+1.23f*ramp(walk,85,134)*(1-ramp(walk,150,201)));
    float weight = 1-ramp(t,79,84)+ramp(t,144,149)-ramp(t,259,264);
    game.moods[SPONGEBOB].face = t >= 85 && t < 142 ? (evening ? FACE_HAPPY : FACE_CURIOUS) : FACE_NORMAL;
    if (t >= 264) {
        pair(along,depth,t < 275 ? evening : !evening,MECHA_IDLE,t-264,1);
        game.walkers[SPONGEBOB].left = t < 281 ? !evening : evening;
    } else if (t >= 84 && t <= 144) {
        int clip = evening ? MECHA_CHEER : MECHA_DENY;
        float frame = t-(evening ? 89 : 95);
        int count = bot.rig.clips[clip].count;
        if (frame >= 0 && frame < count)
            pair(along,depth,evening,clip,frame,ramp(frame,0,3)*(1-ramp(frame,count-3,count)));
        else pair(along,depth,evening,MECHA_IDLE,0,1);
    } else pair(along,depth,evening,MECHA_WALK,walk*1.94f,weight);
    return 1+1.05f*ramp(t,0,86)-.49f*ramp(t,133,200)-.56f*ramp(t,236,299);
}

static void film(const char *dir)
{
    for (int i = 0; i < 2*TAKE; ++i) {
        bool evening = i >= TAKE;
        if (i%TAKE == 0) scene(evening);
        if (evening) game.sky_ticks = DUSK+(int)(23*SIM_HZ*ramp(i-TAKE,173,299));
        float lens = crossing(evening);
        char name[16];
        snprintf(name,sizeof name,"%04d",i);
        save(shot(lens),dir,name);
        CHECK(sim_advance(&game.clock,1./SIM_HZ,false) == 1);
    }
}

static void pictures(const char *dir, const char *prop)
{
    scene(false);
    game.clock.ticks = 61;
    pair(-1.7f,.7f,false,MECHA_WALK,8,1);
    save(shot(1),dir,"day");
    save(shot(2.2f),dir,"close");
    save(picture(1,true,(Texture2D){0}),dir,"portrait");
    pair(-1.21f,0,false,MECHA_EATING,7,1);
    Texture2D loaf = {0};
    if (prop) {
        loaf = LoadTexture(prop);
        CHECK(loaf.id && loaf.width == 55 && loaf.height == 51);
        SetTextureFilter(loaf,TEXTURE_FILTER_BILINEAR);
    }
    printf("Handoff: hand (%.2f,%.2f) shoulder (%.2f,%.2f)\n",
           bot.hand.x,bot.hand.y,bot.shoulder.x,bot.shoulder.y);
    save(picture(2.65f,false,loaf),dir,"handoff");
    if (loaf.id) UnloadTexture(loaf);
    scene(true);
    pair(1.7f,-.7f,true,MECHA_WALK,23,1);
    save(shot(1.9f),dir,"lamps");
    game.sky_ticks = NIGHT;
    save(shot(1),dir,"night");
    game.sky_ticks = DUSK;
    game.clock.ticks = TAKE+116;
    save(shot(crossing(true)),dir,"cheer");
    scene(false);
    game.clock.ticks = 202;
    save(shot(crossing(false)),dir,"passing");
}

// Read the actual cutout, including the claw tips and the moving eye cards.
// Render textures have their origin at the lower left.
static void performances(void)
{
    const int frames[] = {50,30,50,56,50,10,38};
    CHECK(bot.rig.bones == 17 && bot.rig.vertices == 388 && bot.rig.triangles == 362);
    CHECK(bot.skin.width == 256 && bot.skin.height == 256);
    CHECK(bot.portrait.width == 234 && bot.portrait.height == 212);
    for (int c = 0; c < MECHA_CLIPS; ++c) {
        CHECK(bot.rig.clips[c].count == frames[c]);
        Image first = {0};
        int changed = 0;
        float lift = 0;
        for (int i = 0; i < frames[c]; ++i) {
            impostor_pose(&bot,&art,c,i,1);
            Image im = LoadImageFromTexture(bot.sheet.texture);
            CHECK(im.data && im.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            Rectangle bounds = GetImageAlphaBorder(im,.5f);
            CHECK(bounds.x > 4 && bounds.y > 4 && bounds.x+bounds.width < im.width-4 &&
                  bounds.y+bounds.height < im.height-4);
            CHECK(bounds.width > 130 && bounds.height > 200);
            float high = bounds.y/4-18;
            lift = fmaxf(high,lift);
            CHECK(high >= -1 && high < (c == MECHA_CHEER ? 14 : 4));
            if (!i) first = im;
            else {
                if (memcmp(first.data,im.data,(size_t)im.width*im.height*4)) ++changed;
                UnloadImage(im);
            }
        }
        CHECK(changed >= frames[c]/2);
        if (c == MECHA_CHEER) CHECK(lift > 10);
        if (c == MECHA_WALK) CHECK(lift > 1);
        UnloadImage(first);
    }
}

static bool different(Color a, Color b)
{
    return abs(a.r-b.r)+abs(a.g-b.g)+abs(a.b-b.b) > 40;
}

static int changes(Image a, Image b, Vector2 center, float rx, float ry)
{
    int total = 0;
    for (int y = (int)(center.y-ry); y <= center.y+ry; ++y)
        for (int x = (int)(center.x-rx); x <= center.x+rx; ++x) {
            int i = y*a.width+x;
            total += different(((Color *)a.data)[i],((Color *)b.data)[i]);
        }
    return total;
}

static void zooms(void)
{
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom)
        for (int left = 0; left < 2; ++left) {
            game.camera.zoom = zoom;
            float z = zoom_scale(zoom), side = left ? -1 : 1;
            scene(left);
            pair(-side*2,0,left,MECHA_EATING,7,1);
            CHECK(fabsf(bot.hand.x-side*26.54f) < .1f && fabsf(bot.hand.y+33.19f) < .1f);
            Vector2 feet = cell_screen(game.camera,bot.position.x,bot.position.y);
            Vector2 rivet = {feet.x-side*11.5f*z,feet.y-33.58f*z};
            CHECK(impostor_shoulder(&bot,game.camera,rivet));
            CHECK(impostor_shoulder(&bot,game.camera,(Vector2){rivet.x+7*z,rivet.y}));
            CHECK(!impostor_shoulder(&bot,game.camera,(Vector2){rivet.x+9*z,rivet.y}));
            CHECK(!impostor_shoulder(&bot,game.camera,feet));
            CHECK(!impostor_shoulder(&bot,game.camera,impostor_point(&bot,game.camera,bot.hand)));
            Image both = shot(1);
            art.impostor = NULL;
            Image alone = shot(1);
            art.impostor = &bot;
            CHECK(changes(both,alone,rivet,3*z,3*z) > 10*z*z);
            CHECK(changes(both,alone,(Vector2){feet.x,feet.y+4*z},10*z,2*z) > 15*z*z);
            CHECK(!changes(both,alone,(Vector2){feet.x-side*30*z,feet.y-59*z},3*z,3*z));
            UnloadImage(both);
            UnloadImage(alone);
            game.sky_ticks = NIGHT;
            UnloadImage(shot(1));
        }
}

// Where both cover the street, the nearer one's opaque pixels must win.
static void passing(void)
{
    scene(false);
    game.winter.flurry = 0;
    for (int front = 0; front < 2; ++front) {
        pair(0,front ? .5f : -.5f,false,MECHA_IDLE,0,1);
        Image both = shot(1);
        art.impostor = NULL;
        Image real = shot(1);
        game.walkers[SPONGEBOB].position = (Vector2){5,5};
        Image road = shot(1);
        art.impostor = &bot;
        Image metal = shot(1);
        int over = 0, right = 0;
        for (int i = 0; i < VIEW_W*VIEW_H; ++i) {
            Color b = ((Color *)road.data)[i], r = ((Color *)real.data)[i], m = ((Color *)metal.data)[i];
            if (!different(m,b) || !different(r,b) || !different(m,r)) continue;
            ++over;
            right += !different(((Color *)both.data)[i],front ? m : r);
        }
        CHECK(over > 3500 && right > .9f*over);
        UnloadImage(both);
        UnloadImage(real);
        UnloadImage(road);
        UnloadImage(metal);
    }
    game.winter.flurry = 1;
}

static void timing(void)
{
    scene(true);
    for (int fast = 0; fast < 2; ++fast) {
        game.fast = fast;
        game.clock = (SimClock){0};
        int active = sim_advance(&game.clock,1./SIM_HZ,false);
        CHECK(active == 1 && production_ticks(active,game.fast) == (fast ? 20 : 1));
        crossing(true);
        Image moving = shot(1);
        CHECK(!sim_advance(&game.clock,1,true));
        crossing(true);
        Image paused = shot(1);
        CHECK(!memcmp(moving.data,paused.data,VIEW_W*VIEW_H*4));
        CHECK(sim_advance(&game.clock,4./SIM_HZ,false) == 4);
        crossing(true);
        Image next = shot(1);
        Vector2 p = impostor_point(&bot,game.camera,(Vector2){0,-34});
        CHECK(changes(next,moving,p,50,70) > 500);
        CHECK(fabsf(bot.position.x-street(136.f/32,-.32f).x) < .001f);
        UnloadImage(next);
        UnloadImage(paused);
        UnloadImage(moving);
    }
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Mecha SpongeBob");
    if (!IsWindowReady()) return 77;
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art) && impostor_load(&bot));
    stage();
    if ((argc == 3 || argc == 4) && !strcmp(argv[1],"--pictures")) pictures(argv[2],argc == 4 ? argv[3] : NULL);
    else if (argc == 3 && !strcmp(argv[1],"--clip")) film(argv[2]);
    else {
        CHECK(argc == 1);
        performances();
        zooms();
        passing();
        timing();
        rlCheckErrors();
    }
    art.impostor = NULL;
    impostor_free(&bot);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return EXIT_SUCCESS;
}
