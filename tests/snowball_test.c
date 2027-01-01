/* HEX-790. No sound device, saved towns or visible windows. Run with
 * --pictures DIR or --clip DIR for stills or 15 seconds at 30 Hz. */
#include "editor.h"
#include "core/prizes.h"
#include "render/lighting.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { DAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };
static const int cast[] = {SPONGEBOB,PATRICK,SQUIDWARD,PLANKTON,SANDY,KRABS};
static const int houses[] = {PINEAPPLE,ROCK_HOME,MOAI,CHUM_BUCKET,FORT_SQUIDWARD};
static Game game;
static Art art;

static void put(int who, int x, int y)
{
    game.walkers[who].position = (Vector2){x,y};
    game.walkers[who].cell = game.neighbors[who] = (Cell){x,y};
}

static void look(int zoom, float x, float y)
{
    game.camera = (TownCamera){project(17.5f,17.5f),zoom};
    game.camera.center.x += x;
    game.camera.center.y += y;
}

static void stage(void)
{
    game_init(&game);
    game.town = (Town){0};
    day_init(&game.day);
    game.day.sectors = 0xffff;
    game.mode = STORY;
    game.bubbles = false;
    game.winter.snow = true;
    game.sky_ticks = DAY;
    // Clear the central stretch of street and leave the reef at its edges.
    for (int x = 8; x <= 26; ++x)
        for (int y = 8; y <= 26; ++y)
            if (abs(x-y) <= 7 && x+y >= 21 && x+y <= 41)
                for (int p = 0; p < 2; ++p) day_clear(&game.day,(Cell){x,y},p);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        put(i,-90,120);
        if (snow_thrower(i) && i != KRABS) game.day.lots[day_home_lot(i)] = (Cell){12,12};
    }
    for (int i = 0; i < 6; ++i) CHECK(day_present(&game.day,cast[i]));
    look(ZOOM_MAX,0,-66);
}

static void add(int kind, int x, int y, int facing)
{
    CHECK(town_place_facing(&game.town,footprints,(Object){kind,x,y},-1,facing));
}

static Thrower *aim(int who, SnowAim what, int target)
{
    Thrower *t = &game.snowballs.throwers[who];
    t->aim = what;
    t->target = target;
    return t;
}

static void tick(int n)
{
    for (int i = 0; i < n; ++i) {
        ++game.clock.ticks;
        snow_step(&game);
    }
}

static void gifts(void)
{
    game_init(&game);
    FirstDay *d = &game.day;
    Town *town = &game.town;
    day_init(d);
    CHECK(day_town(d,town) && day_build(d,town,(Object){PINEAPPLE,11,22}));
    CHECK(!prize_win(d,FORT_SQUIDWARD));
    const int trees[] = {PINK_CORAL_TREE,SILVER_TREE};
    for (int i = 0; i < 2; ++i) {
        int kind = trees[i];
        CHECK(prize_win(d,kind) && prizes_stored(d,kind) == 1);
        CHECK(prize_place(d,town,i,(Object){kind,16+i,16},1));
        int index = prize_index(d,town,i);
        CHECK(index >= 0 && prize_slot(d,town,index) == i && town->flipped[index] == 1);
        CHECK(day_valid(d));
    }
    for (int i = 0; i < 2; ++i) {
        CHECK(prize_store(d,town,i) && prizes_stored(d,trees[i]) == 1);
        CHECK(d->prizes[i].facing == 1 && day_valid(d));
    }
}

static void pelting(void)
{
    stage();
    add(PINEAPPLE,17,17,0);
    CHECK(!snow_thrower(DAVE) && !snow_thrower(-1) && !snow_thrower(RESIDENT_COUNT));
    CHECK(isfinite(snow_spot_cost(&game,PINEAPPLE,(Cell){15,21})));
    CHECK(isinf(snow_spot_cost(&game,PINEAPPLE,(Cell){15,15})));
    CHECK(isinf(snow_spot_cost(&game,MOAI,(Cell){15,21})));
    CHECK(isinf(snow_spot_cost(&game,GARDEN,(Cell){15,21})));
    CHECK(snow_fight_cost((Cell){0,0},(Cell){3,-3}) == 0);
    CHECK(isinf(snow_fight_cost((Cell){0,0},(Cell){1,1})));
    for (int i = 0; i < 6; ++i) {
        CHECK(snow_thrower(cast[i]));
        aim(cast[i],AT_HOUSE,PINEAPPLE);
        put(cast[i],15+i,21-i);
    }
    int releases[6] = {0}, hits[6] = {0};
    for (int frame = 0; frame < 360; ++frame) {
        tick(1);
        for (int i = 0; i < 6; ++i) {
            const Thrower *t = &game.snowballs.throwers[cast[i]];
            CHECK(snow_busy(&game,cast[i]));
            if (snow_thrown(t)) {
                CHECK(t->frame == snow_release(cast[i])+2);
                ++releases[i];
            }
            if (snow_landed(t)) {
                CHECK(!t->ball.miss && t->ball.target == PINEAPPLE);
                ++hits[i];
            }
        }
    }
    for (int i = 0; i < 6; ++i) {
        CHECK(hits[i] >= 4 && releases[i]-hits[i] <= 1);
        aim(cast[i],NO_AIM,0);
    }
    SnowyHouse *h = &game.snowballs.houses[snow_house(PINEAPPLE)];
    CHECK(h->depth == 1 && h->splats[SNOW_SPLATS-1].ticks);
    tick(50);
    CHECK(!snow_busy(&game,SQUIDWARD));
    game.town.objects[0].x = -15;
    game.town.flipped[0] = 3;
    tick(1);
    CHECK(h->depth == 1);
    tick(30*SIM_HZ);
    CHECK(h->depth > 0 && h->depth < .7f && !h->splats[0].ticks);
    tick(30*SIM_HZ);
    CHECK(!h->depth && !h->due);
    aim(SANDY,AT_HOUSE,PINEAPPLE);
    tick(120);
    CHECK(h->depth);
    game.winter.snow = false;
    tick(90);
    CHECK(!h->depth && !h->splats[0].ticks);
    game.winter.snow = true;
    tick(120);
    CHECK(h->depth && town_remove(&game.town,0));
    tick(1);
    CHECK(!h->depth && !snow_busy(&game,SANDY));
}

static void fight(int a, int b)
{
    put(a,16,19);
    put(b,19,16);
    aim(a,AT_RIVAL,b);
    aim(b,AT_RIVAL,a);
}

static void changes(void)
{
    stage();
    put(SPONGEBOB,15,21);
    add(MOAI,17,17,0);
    Thrower *a = aim(SPONGEBOB,AT_HOUSE,MOAI);
    tick(7*SPONGEBOB%16+snow_release(SPONGEBOB)+2);
    CHECK(snow_thrown(a));
    game.town.objects[0].x += 2;
    tick(a->ball.flight-1);
    CHECK(snow_landed(a) && a->ball.miss && !game.snowballs.houses[snow_house(MOAI)].due);
    tick(84);
    CHECK(game.snowballs.houses[snow_house(MOAI)].depth > 0);

    // The thrower can leave, but a released shot still belongs to the house.
    stage();
    add(PINEAPPLE,17,17,0);
    put(SPONGEBOB,15,21);
    aim(SPONGEBOB,AT_HOUSE,PINEAPPLE);
    tick(7*SPONGEBOB%16+snow_release(SPONGEBOB)+2);
    CHECK(snow_thrown(a));
    aim(SPONGEBOB,NO_AIM,0);
    tick(a->ball.flight-1);
    CHECK(!snow_busy(&game,SPONGEBOB) && snow_landed(a));
    CHECK(game.snowballs.houses[snow_house(PINEAPPLE)].splats[0].ticks == 1);

    stage();
    fight(SPONGEBOB,PATRICK);
    tick(snow_release(SPONGEBOB)+2);
    CHECK(snow_thrown(a) && !a->ball.miss);
    tick(a->ball.flight-2);
    fight(SPONGEBOB,SANDY);
    tick(1);
    CHECK(!snow_busy(&game,PATRICK) && !a->cheer && !a->ball.ticks);
    CHECK(a->frame == 1 && !game.snowballs.throwers[SANDY].struck);
    tick(250);
    CHECK(game.snowballs.throwers[SANDY].throws);

    // Production can run at 20x. The visible action uses the same active
    // ticks, whether delivered one at a time or all in one call.
    stage();
    add(PINEAPPLE,17,17,0);
    put(KRABS,15,21);
    aim(KRABS,AT_HOUSE,PINEAPPLE);
    game.fast = true;
    animate_steps(&game,20);
    CHECK(game.snowballs.throwers[KRABS].frame == 20-7*KRABS%16);
}

static void duels(void)
{
    for (int k = 0; k < 6; ++k) {
        int a = cast[k], b = cast[(k+1)%6];
        stage();
        fight(a,b);
        int last = -1, hits = 0, dodges = 0;
        for (int i = 0; i < 1000; ++i) {
            tick(1);
            Thrower *t = game.snowballs.throwers;
            CHECK(!game.walkers[a].left && game.walkers[b].left);
            CHECK(!t[a].frame || !t[b].frame);
            for (int j = 0; j < 2; ++j) {
                int who = j ? b : a, other = j ? a : b;
                if (!snow_landed(t+who)) continue;
                CHECK(last != who);
                last = who;
                if (t[who].ball.miss) {
                    ++dodges;
                    CHECK(!t[other].struck && snow_duck(&game,other) > .9f);
                } else {
                    ++hits;
                    CHECK(t[other].struck == 1 && t[who].cheer);
                }
            }
        }
        CHECK(hits && dodges);
        aim(a,NO_AIM,0);
        tick(1);
        CHECK(!snow_busy(&game,b) && !snow_ahead(&game,-INFINITY));
    }
}

static Image picture(void)
{
    if (game.mode == STORY) pose_actors(&game,&art);
    else pose_snowballs(&game,&art);
    BeginDrawing();
    ClearBackground(BLACK);
    draw_landscape(&game,&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    rlDrawRenderBatchActive();
    Image img = LoadImageFromScreen();
    EndDrawing();
    CHECK(img.width == VIEW_W && img.height == VIEW_H);
    return img;
}

static void keep(Image img, const char *path, const char *name)
{
    char file[1024];
    snprintf(file,sizeof file,"%s/%s.png",path,name);
    CHECK(ExportImage(img,file));
    UnloadImage(img);
}

static void cut(Image *sheet, int x, int y, int w, int h)
{
    Image img = picture();
    ImageDrawImageRec(sheet,img,(Rectangle){(VIEW_W-w)/2,(VIEW_H-h)/2,w,h},(Vector2){x*w,y*h},WHITE);
    UnloadImage(img);
}

// Check the actual alpha in each elevation, including mirror, rear and both
// at once. The snow texture is in picture coordinates before the mirror.
static void surfaces(void)
{
    for (int j = 0; j < SNOW_HOUSES; ++j) {
        int k = houses[j];
        CHECK(snow_house(k) == j);
        stage();
        add(k,17,17,0);
        aim(SQUIDWARD,AT_HOUSE,k);
        put(SQUIDWARD,15,21);
        tick(500);
        for (int f = 0; f < (k == FORT_SQUIDWARD ? 1 : 4); ++f) {
            game.town.flipped[0] = f;
            Snowballs before = game.snowballs;
            game.sky_ticks = NIGHT;
            look(ZOOM_MIN,0,0);
            UnloadImage(picture());
            look(ZOOM_MAX,100,-12);
            UnloadImage(picture());
            CHECK(!memcmp(&before,&game.snowballs,sizeof before));
            const Image *mask = object_mask(&game,&art,game.town.objects[0],f);
            CHECK(art.cast->snow_visible[j]);
            Image snow = LoadImageFromTexture(art.cast->snow_sheet[j].texture);
            int marked = 0, outside = 0;
            for (int y = 0; y < snow.height; ++y)
                for (int x = 0; x < snow.width; ++x) {
                    if (GetImageColor(snow,x,snow.height-1-y).a < 180) continue;
                    int u = (int)((x+.5f)*mask->width/snow.width);
                    int v = (int)((y+.5f)*mask->height/snow.height);
                    ++marked;
                    outside += GetImageColor(*mask,u,v).a < 20;
                }
            if (marked <= 3500 || outside >= 12)
                fprintf(stderr,"%s facing %d: %d marked, %d outside\n",catalog[k].name,f,marked,outside);
            CHECK(marked > 3500 && outside < 12);
            UnloadImage(snow);
        }
    }
    stage();
    add(FORT_SQUIDWARD,17,17,0);
    game.winter.snow = false;
    game.mode = SANDBOX;
    Vector2 door = building_door(game.town.objects[0],0);
    Vector2 p = cell_screen(game.camera,door.x,door.y);
    Rectangle box = object_box(&game,&art,game.town.objects[0],0);
    CHECK(fabsf(p.x-box.x-115*box.width/146) < .1f && fabsf(p.y-box.y-386*box.height/408) < .1f);
    Image a = picture();
    tick(23);
    Image b = picture();
    int changes = 0;
    for (int y = 0; y < 175; ++y)
        for (int x = 545; x < 735; ++x)
            changes += abs(GetImageColor(a,x,y).r-GetImageColor(b,x,y).r) > 30;
    CHECK(changes > 30);
    UnloadImage(a);
    UnloadImage(b);
}

static void glass(void)
{
    // Choose a hit that covers the center of the Pineapple porthole. Compare
    // the same night frame with the light mask enabled and disabled.
    stage();
    add(PINEAPPLE,17,17,0);
    game.sky_ticks = NIGHT;
    SnowyHouse *h = &game.snowballs.houses[snow_house(PINEAPPLE)];
    h->calm = 20;
    h->splats[0].seed = 3298; // (90.58,135) on the 220 grid.
    Rectangle box = object_box(&game,&art,game.town.objects[0],0);
    int x = (int)(box.x+box.width*91/220), y = (int)(box.y+box.height*134/220);
    Texture2D pane = art.glass[PINEAPPLE];
    for (int test = 0; test < 4; ++test) {
        h->splats[0].ticks = test == 1 ? 8 : 0;
        if (test >= 2) {
            // Send a ball across the same pixel, first behind the wall
            // and then in front. Only the nearer one should cut the light.
            int tick = test == 2 ? 19 : 10;
            float u = tick/20.f;
            Rectangle hand = art.cast->release[SPONGEBOB];
            float reach = hand.x+.5f*hand.width;
            float height = -(hand.y+.5f*hand.height)*(1-u)+52*.64f*u+96*u*(1-u);
            Vector2 base = cell_screen(game.camera,17.5,17.5);
            float dx = (x-base.x)/128, dy = ((y-base.y)*.5f+height)/32;
            Vector2 to = {17.5f+dy+dx,17.5f+dy-dx};
            Vector2 from = {to.x-reach/64,to.y+reach/64};
            game.snowballs.throwers[SPONGEBOB].ball = (Snowball){tick,20,AT_RIVAL,PLANKTON,false,from,to,1};
            CHECK(!!snow_ahead(&game,base.y) == (test == 3));
        }
        Image lit = picture();
        art.glass[PINEAPPLE] = (Texture2D){0};
        Image dark = picture();
        art.glass[PINEAPPLE] = pane;
        int diff = GetImageColor(lit,x,y).r-GetImageColor(dark,x,y).r;
        CHECK(test%2 ? !diff : diff > 40);
        UnloadImage(lit);
        UnloadImage(dark);
    }
}

static void dress(int outfit)
{
    CHECK(outfit_earn(&game.day,outfit));
    CHECK(outfit_wear(&game.day,outfit_defs[outfit].who,outfit));
}

// Measure the supersampled cast cell itself, including the tree star and
// Plankton's antennae, at the frames of greatest reach.
static void bounds(void)
{
    stage();
    Rectangle release = art.cast->release[PLANKTON];
    CHECK(fabsf(release.y+.5f*release.height+95) < 1); // Full leap at release.
    add(PINEAPPLE,17,17,0);
    dress(OUTFIT_TREE);
    dress(OUTFIT_SANTA);
    dress(OUTFIT_SQUIDWARD_SANTA);
    dress(OUTFIT_NAVY);
    for (int i = 0; i < 6; ++i) {
        aim(cast[i],AT_HOUSE,PINEAPPLE);
        put(cast[i],15,21);
    }
    tick(1);
    for (int frame = 1; frame <= 60; ++frame) {
        for (int i = 0; i < 6; ++i)
            game.snowballs.throwers[cast[i]].frame = 1+(frame-1)%art.cast->throw_rig[cast[i]].clips[0].count;
        pose_actors(&game,&art);
        Image sheet = LoadImageFromTexture(art.cast->sheet.texture);
        int side = sheet.width/4;
        for (int i = 0; i < 6; ++i) {
            int x = cast[i]%4*side, y = sheet.height-(1+cast[i]/4)*side;
            for (int j = 0; j < side; ++j) {
                CHECK(!GetImageColor(sheet,x+j,y).a && !GetImageColor(sheet,x+j,y+side-1).a);
                CHECK(!GetImageColor(sheet,x,y+j).a && !GetImageColor(sheet,x+side-1,y+j).a);
            }
        }
        UnloadImage(sheet);
    }
}

// Compare the exact same stagger with and without winter snow. A hit can
// change the color of a jacket or face, but cannot grow the silhouette.
static void struck(void)
{
    stage();
    fight(SPONGEBOB,PATRICK);
    tick(1);
    Thrower *t = &game.snowballs.throwers[PATRICK];
    t->struck = 19;
    pose_actors(&game,&art);
    Image hit = LoadImageFromTexture(art.cast->sheet.texture);
    game.winter.snow = false;
    pose_actors(&game,&art);
    Image bare = LoadImageFromTexture(art.cast->sheet.texture);
    int side = hit.width/4, changed = 0;
    for (int y = hit.height-(PATRICK/4+1)*side; y < hit.height-PATRICK/4*side; ++y)
        for (int x = PATRICK%4*side; x < (PATRICK%4+1)*side; ++x) {
            Color p = GetImageColor(hit,x,y), q = GetImageColor(bare,x,y);
            CHECK(p.a == q.a);
            changed += p.a && p.b > q.b+50;
        }
    CHECK(changed > 500);
    UnloadImage(hit);
    UnloadImage(bare);
}

static void scene(bool fort)
{
    stage();
    game.winter.flurry = .78f;
    look(ZOOM_MAX,0,fort ? -83 : -57);
    if (fort) {
        add(FORT_SQUIDWARD,17,17,0);
        put(PATRICK,21,15);
        put(SPONGEBOB,15,21);
        add(PINK_CORAL_TREE,16,19,0);
        add(SILVER_TREE,19,16,1);
    } else {
        add(PINEAPPLE,14,20,0);
        add(ROCK_HOME,20,14,1);
        put(PATRICK,20,18);
        put(SPONGEBOB,18,20);
        add(PINK_CORAL_TREE,13,22,0);
        add(SILVER_TREE,22,13,1);
    }
    for (int i = 11; i <= 29; ++i)
        game.town.paths[40-i][i] = game.town.paths[41-i][i] = true;
    aim(PATRICK,AT_HOUSE,fort ? FORT_SQUIDWARD : PINEAPPLE);
    aim(SPONGEBOB,AT_HOUSE,fort ? FORT_SQUIDWARD : ROCK_HOME);
}

static void pictures(const char *path)
{
    stage();
    game.winter.flurry = .7f;
    add(PINEAPPLE,17,17,0);
    add(HOLIDAY_TREE,20,16,0);
    add(PINK_CORAL_TREE,15,23,0);
    add(SILVER_TREE,12,20,0);
    put(SQUIDWARD,15,21);
    Thrower *t = aim(SQUIDWARD,AT_HOUSE,PINEAPPLE);
    look(ZOOM_MAX,-80,-55);
    tick(300);
    while (t->ball.ticks != 8) tick(1);
    keep(picture(),path,"1-pineapple");

    Image sheet = GenImageColor(6*316,6*322,BLACK);
    for (int j = 0; j < 6; ++j) {
        stage();
        add(PINEAPPLE,17,17,0);
        int who = cast[j];
        put(who,15,21);
        t = aim(who,AT_HOUSE,PINEAPPLE);
        look(ZOOM_MAX,-179,-52);
        int r = snow_release(who);
        const int frames[] = {1,13,r-8,r-2,r+1,r+5};
        for (int i = 0; i < 6; ++i) {
            while (t->frame != frames[i]) tick(1);
            cut(&sheet,i,j,316,322);
        }
    }
    keep(sheet,path,"2-steps");

    sheet = GenImageColor(5*264,2*572,BLACK);
    for (int j = 0; j < 5; ++j) {
        stage();
        add(houses[j],17,17,0);
        put(SQUIDWARD,15,21);
        aim(SQUIDWARD,AT_HOUSE,houses[j]);
        tick(504);
        look(ZOOM_MAX,0,-106);
        cut(&sheet,j,0,264,572);
        game.sky_ticks = NIGHT;
        cut(&sheet,j,1,264,572);
    }
    keep(sheet,path,"3-houses");

    stage();
    fight(SPONGEBOB,PATRICK);
    for (int i = 12; i <= 23; ++i)
        game.town.paths[35-i][i] = game.town.paths[36-i][i] = true;
    game.winter.flurry = .55f;
    look(ZOOM_MAX,0,-49);
    sheet = GenImageColor(2*688,3*304,BLACK);
    int count = 0;
    for (int frame = 0; frame < 800 && count < 6; ++frame) {
        tick(1);
        Thrower *a = &game.snowballs.throwers[SPONGEBOB], *b = &game.snowballs.throwers[PATRICK];
        if ((count == 0 && a->ball.ticks == 7) || (count == 1 && b->struck == 5) ||
            (count == 2 && b->struck == 53) || (count == 3 && b->ball.ticks == 8) ||
            (count == 4 && a->struck == 8) ||
            (count == 5 && (snow_duck(&game,PATRICK) > .95f || snow_duck(&game,SPONGEBOB) > .95f))) {
            cut(&sheet,count%2,count/2,688,304);
            ++count;
        }
    }
    CHECK(count == 6);
    keep(sheet,path,"4-street");

    scene(true);
    game.winter = (Winter){0};
    for (int i = 0; i < RESIDENT_COUNT; ++i) put(i,-90,120);
    sheet = GenImageColor(3*548,2*592,BLACK);
    const int zoom[] = {ZOOM_MIN,ZOOM_HOME,ZOOM_MAX};
    for (int i = 0; i < 6; ++i) {
        look(zoom[i%3],0,-102);
        game.sky_ticks = i < 3 ? DAY : NIGHT;
        game.clock.ticks = 10*i;
        cut(&sheet,i%3,i/3,548,592);
    }
    keep(sheet,path,"5-fort");
}

static void film(const char *path)
{
    for (int i = 0; i < 450; ++i) {
        if (i == 0 || i == 225) scene(i >= 225);
        tick(1);
        char name[16];
        snprintf(name,sizeof name,"%04d",i);
        keep(picture(),path,name);
    }
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    gifts();
    pelting();
    changes();
    duels();
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Snow Wars");
    if (!IsWindowReady()) return 77;
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    if (argc == 3 && !strcmp(argv[1],"--pictures")) pictures(argv[2]);
    else if (argc == 3 && !strcmp(argv[1],"--clip")) film(argv[2]);
    else {
        CHECK(argc == 1);
        surfaces();
        glass();
        bounds();
        struck();
    }
    art_unload(&art);
    CloseWindow();
    return 0;
}
