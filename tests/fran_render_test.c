/* HEX-791: Fran is a holiday visitor only in this hidden art review.
 * --pictures DIR writes the stills. --clip DIR writes a sequence at 30 Hz. */
#include "editor.h"
#include "core/elapsed.h"
#include "render/boardwalk.h"
#include "render/fran.h"
#include "ui/widgets.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); exit(1); } } while (0)

static Game game;
static Art art;
static Fran fran;
enum { DAY = 300*SIM_HZ, DUSK = 614*SIM_HZ, NIGHT = 750*SIM_HZ };

// Along and across a road in half tiles, with the shooter on the far side.
static Vector2 street(float along, float depth)
{
    return (Vector2){22+(depth+along)*.5f,22+(depth-along)*.5f};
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
    game.winter = (Winter){.snow=true,.flurry=1};
    game.camera = (TownCamera){project(21,21),ZOOM_MAX};
    game.sky_ticks = DAY;
    static const int pieces[][3] = {
        {MOAI,6,-8}, {ROCK_HOME,-10,-8}, {HOLIDAY_TREE,0,-8},
        {GIFT_STACK_3,-2,-10}, {GIFT_STACK_2,2,-10},
        {GARLAND_POLE,-7,-3}, {GARLAND_POLE,7,-3},
        {HOLIDAY_TREE,-9,-3}, {HOLIDAY_TREE,9,-3},
        {STREET_LIGHT,-3,-3}, {STREET_LIGHT,1,-5},
        {LAWN_REINDEER,-5,-3}, {BOTTLE_SHOOTER,5,-3},
        {WINTER_PLANT_5,-1,-7}, {WINTER_PLANT_5,1,-7},
        {CANDY_ARCH,-8,4}, {SNOW_GLOBE,8,4},
        {HOLIDAY_TREE,-6,6}, {HOLIDAY_TREE,6,6},
        {GIFT_STACK_2,-4,6}, {GIFT_STACK_3,4,6},
        {WINTER_PLANT_2,-2,6}, {WINTER_PLANT_2,2,6},
        {GARLAND_POLE,-5,5}, {GARLAND_POLE,5,5}
    };
    for (size_t i = 0; i < sizeof pieces/sizeof *pieces; ++i) {
        int k = pieces[i][0];
        Vector2 p = street(pieces[i][1],pieces[i][2]);
        CHECK(town_place(&game.town,footprints,(Object){k,(int)p.x,(int)p.y},-1));
        if (k == STREET_LIGHT) {
            game.town.light_mode[game.town.count-1] = 1;
            game.town.flipped[game.town.count-1] = pieces[i][1] < 0;
        }
        if (k == BOTTLE_SHOOTER) {
            Vector2 post = {p.x-1.1f,p.y+.6f};
            stan_send(&game.winter,post,post,true);
            for (int j = 0; j < SIM_HZ; ++j) winter_step(&game.winter);
        }
    }
    CHECK(game.winter.visitor && stan_ready(&game.winter) && !game.winter.faint);
    CHECK(!art.fran && !art.impostor);
    art.fran = &fran;
}

static Vector2 feet(void)
{
    return cell_screen(game.camera,fran.position.x,fran.position.y);
}

static float ease(float t, float from, float to)
{
    float u = fmaxf(0,fminf(1,(t-from)/(to-from)));
    return u*u*(3-2*u);
}

enum { BITE = 220, CHANGE = BITE+24, LENGTH = 17*SIM_HZ };
static const float lane = 1.875f;

// Resource 9100 floats over to the nearer hand, then follows it up to
// the lips. The note stays upright, even when the actor turns.
static void note(float t)
{
    if (t <= 168 || t >= CHANGE) return;
    float arrive = ease(t,168,206), reach = ease(t,216,237), bite = ease(t,235,CHANGE);
    float x = 44+23*(1-arrive), y = -42-6*sinf(arrive*PI)+2*sinf((t-168)*.17f);
    x += reach*(fran.hand.x+6-x);
    y += reach*(fran.hand.y-5-y);
    x += bite*(fran.mouth.x-x);
    y += bite*(fran.mouth.y-y);
    float z = zoom_scale(game.camera.zoom);
    float h = z*17*ease(t,168,184)*(1-.4f*reach)*(1-bite);
    float w = h*fran.cheer.width/fran.cheer.height;
    Vector2 p = feet();
    DrawTexturePro(fran.cheer,(Rectangle){0,0,fran.cheer.width,fran.cheer.height},
                   (Rectangle){p.x+z*x-w/2,p.y+z*y-h/2,w,h},(Vector2){0},0,WHITE);
}

static Image picture(float lens, float x, float y, float prop, int portrait)
{
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(BLACK);
    Vector2 center = {VIEW_W/2,VIEW_H/2};
    BeginMode2D((Camera2D){.target={center.x+x,center.y+y},.offset=center,.zoom=lens});
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    note(prop);
    EndMode2D();
    if (portrait >= 0) {
        // Check the crop behind the same name plank as the foreman's.
        Ui ui = {.game=&game,.art=&art,.draw=true};
        draw_fran_portrait(&art,portrait,(Rectangle){87,459,166,192});
        ui_plank(&ui,(Rectangle){78,639,184,48});
        ui_text(&ui,art.title,"Fran",(Vector2){170,662},30,UI_HONEY);
        rlDrawRenderBatchActive();
    }
    Image img = LoadImageFromScreen();
    EndDrawing();
    CHECK(img.width == VIEW_W && img.height == VIEW_H && img.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return img;
}

static Image shot(void) { return picture(1,0,0,0,-1); }

static void save(Image img, const char *dir, const char *name)
{
    CHECK(ExportImage(img,TextFormat("%s/%s.png",dir,name)));
    UnloadImage(img);
}

// Both Eating clips have a blink with the hand at the mouth. Switch on
// closed eyes, then hold the same camera as she straightens her glasses.
static Image performance(void)
{
    float t = (float)game.clock.ticks+(float)game.clock.remainder;
    float in = fminf(t,60), out = fmaxf(0,fminf(72,t-403));
    fran.position = street(((in-60)*.43f-out*.72f)/32,lane);
    fran.left = t >= 403;
    if (t < 60) fran_pose(&fran,&art,FRAN_IRRITABLE,FRAN_WALK,in,1-ease(t,55,60));
    else if (t < 110) fran_pose(&fran,&art,FRAN_IRRITABLE,FRAN_IDLE,t-60,1);
    else if (t < 170) fran_pose(&fran,&art,FRAN_IRRITABLE,FRAN_DENY,t-110,1);
    else if (t < BITE) fran_pose(&fran,&art,FRAN_IRRITABLE,FRAN_IDLE,t-170,1);
    else if (t < CHANGE) fran_pose(&fran,&art,FRAN_IRRITABLE,FRAN_EATING,(t-BITE)*.5f,1);
    else if (t < 283) fran_pose(&fran,&art,FRAN_NORMAL,FRAN_EATING,t-CHANGE+10,1);
    else if (t < 343) fran_pose(&fran,&art,FRAN_NORMAL,FRAN_IDLE,t-283,1);
    else if (t < 403) fran_pose(&fran,&art,FRAN_NORMAL,FRAN_CHEER,t-343,ease(t,343,348)*(1-ease(t,398,403)));
    else if (t < 475) fran_pose(&fran,&art,FRAN_NORMAL,FRAN_WALK,out,ease(t,403,408)*(1-ease(t,470,475)));
    else fran_pose(&fran,&art,FRAN_NORMAL,FRAN_IDLE,t-475,1);
    game.sky_ticks = DAY+(int)((DUSK-DAY)*ease(t,317,509));
    float close = ease(t,0,96)-ease(t,374,509), face = ease(t,150,217)-ease(t,310,350);
    float pan = ease(t,143,189)-ease(t,261,321);
    return picture(1.58f+2.06f*close+1.56f*face,8+23*pan,53*close-20*face,t,-1);
}

static void film(const char *dir)
{
    for (int i = 0; i < LENGTH; ++i) {
        char name[16];
        snprintf(name,sizeof name,"%04d",i);
        save(performance(),dir,name);
        CHECK(sim_advance(&game.clock,1./SIM_HZ,false) == 1);
        winter_step(&game.winter);
    }
}

static void pictures(const char *dir)
{
    static const struct { int tick; const char *name; } stills[] = {
        {0,"street"},{82,"point"},{202,"holiday-cheer"},{237,"bite"},
        {253,"after"},{300,"normal"},{382,"cheer"},{438,"walk"},{509,"dusk"}
    };
    for (size_t i = 0; i < sizeof stills/sizeof *stills; ++i) {
        while (game.clock.ticks < (unsigned)stills[i].tick) {
            ++game.clock.ticks;
            winter_step(&game.winter);
        }
        save(performance(),dir,stills[i].name);
    }
    for (int m = 0; m < FRAN_MOODS; ++m) {
        fran.position = street(0,lane);
        fran.left = false;
        fran_pose(&fran,&art,m,FRAN_IDLE,0,1);
        game.sky_ticks = DAY;
        save(picture(1.88f,35,0,0,m),dir,m ? "portrait-irritable" : "portrait");
        game.sky_ticks = NIGHT;
        save(shot(),dir,m ? "night-irritable" : "night");
    }
}

static void check_clips(void)
{
    static const int count[FRAN_MOODS][FRAN_CLIPS] = {{60,30,60,49,49,10,38},{50,50,60,60,60,11,60}};
    CHECK(fran.cheer.width == 92 && fran.cheer.height == 112);
    for (int m = 0; m < FRAN_MOODS; ++m) {
        const RigData *r = &fran.rig[m];
        CHECK(r->bones == 20 && r->vertices == (m ? 676 : 665) && r->triangles == (m ? 635 : 628));
        CHECK(fran.skin[m].width == (m ? 128 : 256) && fran.skin[m].height == fran.skin[m].width);
        Image face = LoadImageFromTexture(fran.portrait[m].texture);
        Rectangle box = GetImageAlphaBorder(face,.5f);
        CHECK(box.width > 240 && box.x > 0 && box.x+box.width < face.width && box.y+box.height < face.height);
        for (int c = 0; c < FRAN_CLIPS; ++c) {
            CHECK(r->clips[c].count == count[m][c]);
            int motion = 0;
            Image first = {0};
            for (int t = 0; t < count[m][c]; ++t) {
                fran_pose(&fran,&art,m,c,t,1);
                Image img = LoadImageFromTexture(fran.sheet.texture);
                CHECK(img.data && img.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
                Rectangle b = GetImageAlphaBorder(img,.5f);
                CHECK(b.width > 180 && b.height > 365 && b.x > 3 && b.x+b.width < img.width-3);
                CHECK(b.y+b.height < img.height-3 && fabsf(b.y/6-8) < 2);
                if (!t) first = img;
                else {
                    motion += memcmp(first.data,img.data,(size_t)img.width*img.height*4) != 0;
                    UnloadImage(img);
                }
            }
            CHECK(motion >= count[m][c]/2);
            UnloadImage(first);
        }
        Image still = LoadImageFromTexture(fran.portrait[m].texture);
        CHECK(!memcmp(face.data,still.data,(size_t)face.width*face.height*4));
        UnloadImage(face);
        UnloadImage(still);
    }
}

static int difference(Color a, Color b)
{
    return abs(a.r-b.r)+abs(a.g-b.g)+abs(a.b-b.b);
}

static int changed(Image a, Image b, Vector2 center, float rx, float ry)
{
    int total = 0;
    for (int y = (int)(center.y-ry); y <= center.y+ry; ++y)
        for (int x = (int)(center.x-rx); x <= center.x+rx; ++x) {
            int i = y*a.width+x;
            total += difference(((Color *)a.data)[i],((Color *)b.data)[i]) > 25;
        }
    return total;
}

static void check_street(void)
{
    fran.position = street(0,lane);
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom)
        for (int m = 0; m < FRAN_MOODS; ++m) {
            game.camera.zoom = zoom;
            float z = zoom_scale(zoom);
            Vector2 foot = feet();
            game.sky_ticks = m ? DUSK : DAY;
            fran.left = false;
            fran_pose(&fran,&art,m,FRAN_EATING,12,1);
            Vector2 hand = fran.hand, mouth = fran.mouth;
            CHECK(hand.x > 10 && mouth.x > 10 && fabsf(mouth.y-hand.y) < 4);
            Image right = shot();
            fran.left = true;
            fran_pose(&fran,&art,m,FRAN_EATING,12,1);
            CHECK(fran.hand.x == -hand.x && fran.hand.y == hand.y);
            CHECK(fran.mouth.x == -mouth.x && fran.mouth.y == mouth.y);
            Image left = shot();
            art.fran = NULL;
            Image road = shot();
            art.fran = &fran;
            CHECK(changed(right,left,(Vector2){foot.x,foot.y-50*z},16*z,11*z) > 160*z*z);
            CHECK(changed(left,road,(Vector2){foot.x,foot.y+3*z},8*z,2*z) > 15*z*z);
            CHECK(!changed(right,road,(Vector2){foot.x-24*z,foot.y-51*z},3*z,3*z));
            UnloadImage(right);
            UnloadImage(left);
            UnloadImage(road);
            game.sky_ticks = NIGHT;
            Image dark = shot();
            art.fran = NULL;
            Image empty = shot();
            art.fran = &fran;
            CHECK(changed(dark,empty,(Vector2){foot.x,foot.y-50*z},16*z,11*z) > 160*z*z);
            UnloadImage(dark);
            UnloadImage(empty);
        }
}

// Put the two visitors on opposite sides of each other and compare their
// overlap to the exact pixels each would draw there alone.
static void check_depth(void)
{
    game.winter.flurry = 0;
    game.sky_ticks = DAY;
    game.winter.position = street(0,0);
    for (int front = 0; front < 2; ++front) {
        fran.position = street(0,front ? .5f : -.5f);
        fran_pose(&fran,&art,front,FRAN_IDLE,0,1);
        Image both = shot();
        art.fran = NULL;
        Image stan = shot();
        game.winter.visitor = false;
        Image road = shot();
        art.fran = &fran;
        Image alone = shot();
        int overlap = 0, correct = 0;
        for (int i = 0; i < VIEW_W*VIEW_H; ++i) {
            Color b = ((Color *)road.data)[i], s = ((Color *)stan.data)[i], f = ((Color *)alone.data)[i];
            if (difference(s,b) < 60 || difference(f,b) < 60 || difference(f,s) < 60) continue;
            ++overlap;
            correct += difference(((Color *)both.data)[i],front ? f : s) < 30;
        }
        CHECK(overlap > 2000 && correct > .9f*overlap);
        UnloadImage(both);
        UnloadImage(stan);
        UnloadImage(road);
        UnloadImage(alone);
        game.winter.visitor = true;
    }
}

// Compare the bright bulbs with the same tree unlit. Ground spill alone
// can't tell us whether a bulb has been painted over the visitor's face.
static void check_lamps(void)
{
    game.winter.visitor = false;
    game.sky_ticks = NIGHT;
    game.town.objects[game.town.count++] = (Object){HOLIDAY_TREE,22,22};
    Texture2D bulbs = art.glass[HOLIDAY_TREE];
    for (int m = 0; m < FRAN_MOODS; ++m) {
        int lights[2];
        fran.left = m;
        fran_pose(&fran,&art,m,FRAN_IDLE,0,1);
        for (int front = 0; front < 2; ++front) {
            fran.position = street(0,front ? .65f : -.65f);
            Image lit = shot();
            art.glass[HOLIDAY_TREE] = (Texture2D){0};
            Image dark = shot();
            art.glass[HOLIDAY_TREE] = bulbs;
            Vector2 p = cell_screen(game.camera,22,22);
            lights[front] = changed(lit,dark,(Vector2){p.x,p.y-75},55,90);
            UnloadImage(lit);
            UnloadImage(dark);
        }
        CHECK(lights[0] > 300 && lights[1] > 10 && lights[1] < lights[0]/3);
    }
    --game.town.count;
}

static void check_change(void)
{
    Image normal[3];
    const int ticks[] = {202,CHANGE-1,CHANGE+3};
    for (int fast = 0; fast <= 1; ++fast) {
        game.fast = fast;
        for (int i = 0; i < 3; ++i) {
            game.clock = (SimClock){.ticks=ticks[i]-1};
            int active = sim_advance(&game.clock,1./SIM_HZ,false);
            CHECK(active == 1 && production_ticks(active,game.fast) == (fast ? 20 : 1));
            Image now = performance();
            CHECK(!sim_advance(&game.clock,1,true));
            Image paused = performance();
            CHECK(!memcmp(now.data,paused.data,VIEW_W*VIEW_H*4));
            UnloadImage(paused);
            if (fast) {
                CHECK(!memcmp(now.data,normal[i].data,VIEW_W*VIEW_H*4));
                UnloadImage(now);
            } else normal[i] = now;
        }
    }
    // The note is gone by the blink. The black brows give way to the
    // open-eyed face as the brighter jacket comes into view.
    int red = 0, gone = 0, brows = 0, green = 0;
    for (int y = 175; y < 650; ++y)
        for (int x = 340; x < 1040; ++x) {
            int at = y*VIEW_W+x;
            Color a = ((Color *)normal[0].data)[at], b = ((Color *)normal[2].data)[at];
            if (x > 800) {
                red += a.r > 210 && a.g < 30 && a.b < 30;
                gone += b.r > 210 && b.g < 30 && b.b < 30;
            } else if (y < 330) {
                brows += a.r < 10 && a.g < 10 && a.b < 10 && b.r > 100;
            } else if (y > 460) green += b.g > 110 && b.g > a.g+35 && b.r < 20;
        }
    CHECK(red > 3500 && !gone && brows > 1500 && green > 2000);
    for (int i = 0; i < 3; ++i) UnloadImage(normal[i]);
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Fran");
    if (!IsWindowReady()) return 77;
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art) && fran_load(&fran,&art));
    stage();
    if (argc == 3 && !strcmp(argv[1],"--pictures")) pictures(argv[2]);
    else if (argc == 3 && !strcmp(argv[1],"--clip")) film(argv[2]);
    else {
        CHECK(argc == 1);
        check_clips();
        check_change();
        check_street();
        check_depth();
        check_lamps();
        rlCheckErrors();
    }
    art.fran = NULL;
    fran_free(&fran);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return 0;
}
