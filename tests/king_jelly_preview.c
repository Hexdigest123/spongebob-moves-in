/* HEX-93: review-only look at King Jellyfish above a full town.
 *
 *   king-jelly-preview FOLDER                         render the review pictures
 *   king-jelly-preview --film a|b > frames.rgba       the film, 1280x720 at 30 frames a second
 *   king-jelly-preview --time                         frame time with and without him
 *   king-jelly-preview --watch                        three hours of roaming: whom does he pick?
 *   king-jelly-preview FOLDER NAME a|b X Y ZOOM [night]   him above one spot
 *
 * Built by hand (EXCLUDE_FROM_ALL): not a CTest, not part of the game and never
 * installed. Hidden window, no audio device, no save files. */
#include "editor.h"
#include "core/city_internal.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "render/homes.h"
#include "render/scenery.h"
#include "king_jelly_zapped.h"
#include "render/lighting.h"

#include <math.h>
#include <rlgl.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static KingArt king_art;
static KingFlight flight;
static KingLook look;
static bool here;
static float opacity = 1; // For picture 11: how he'd make way for the pointer.

/* ---- a full town --------------------------------------------------------- */

static int free_lot(const FirstDay *day, int kind)
{
    for (int i = 0; i < LOT_COUNT; ++i)
        if (lot_kinds[i] == kind && !day_placed(day,i)) return i;
    return -1;
}

// The Sandbox starter streets, rebuilt as a fully bought Story town.
static void stage(void)
{
    game_init(&game);
    static Town plan, starter;
    plan = game.town;
    FirstDay *day = &game.day;
    day_init(day);
    CHECK(day_town(day,&starter));
    game.mode = STORY;
    game.walk_seed = 1357;
    game.bubbles = false;
    day->sectors = 0xffff;
    int plot = 3, lights = 0, extras = 0;
    static Object extra[MAX_OBJECTS];
    for (int i = 0; i < plan.count; ++i) {
        Object o = plan.objects[i];
        Cell at = {o.x,o.y};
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
    // An import checks that every lot was earned. Adopt an empty town with
    // the same land and then lay out the stage.
    static FirstDay staged, empty;
    staged = *day;
    day_init(&empty);
    empty.sectors = 0xffff;
    City *city = game.city = city_import(&empty,11);
    CHECK(city && city_attach(city,day));
    *day = staged;
    story_neighbors(&game);
    for (int i = 0; i < extras; ++i) {
        CHECK(game.town.count < MAX_OBJECTS);
        game.town.objects[game.town.count++] = extra[i];
    }
}

// Free sand with a clear margin, away from the streets.
static bool vacant(int x, int y, Footprint f, int margin)
{
    for (int j = -margin; j < f.h+margin; ++j)
        for (int i = -margin; i < f.w+margin; ++i) {
            Cell c = {x+i,y+j};
            if (c.x < 0 || c.y < 0 || c.x >= TOWN_SIZE || c.y >= TOWN_SIZE) return false;
            if (game.town.paths[c.y][c.x] || town_at(&game.town,footprints,c) >= 0 || city_at(game.city,c)) return false;
        }
    return true;
}

static bool add_shop(Station station, int x, int y)
{
    City *city = game.city;
    int kind = chain_kind(station);
    Footprint f = oriented(footprints[kind],0);
    CityBranch b = {.id=city->next_id,.station=station,.number=2,.at={x,y},.slots=branch_slots(station)};
    if (!vacant(x,y,f,1) || city_dynamic_site(city,&game.town,b.at,f,0,false) != PLACE_OK) return false;
    for (int i = 0; i < BRANCH_JOB_COUNT; ++i) b.jobs[i].food = -1;
    CHECK(city->branches = realloc(city->branches,++city->branch_count*sizeof b));
    city->branches[city->branch_count-1] = b;
    city->branch_capacity = city->branch_count;
    city->next_id = b.id+1;
    city_occupy(city,(Object){kind,b.at.x,b.at.y},f,b.id);
    return true;
}

static bool add_home(int x, int y)
{
    City *city = game.city;
    size_t n = city->home_count;
    Footprint f = footprints[CIVILIAN_HOME];
    if (!vacant(x,y,f,1) || city_dynamic_site(city,&game.town,(Cell){x,y},f,0,false) != PLACE_OK) return false;
    CityHome h = {.id=city->next_id,.fish=city->next_id+1,.at={x,y},.rent=HOUSE_RENT,.appearance=27+31*(uint32_t)n,
                  .random=1+(uint32_t)n,.name=(int)n,.favorite=BURGER,.phase=HOUSE_STROLL,
                  .look=city_next_fish_look(city),.left=n%2};
    h.cell = h.next = (Cell){x+f.w,y+f.h-1};
    CHECK(city->homes = realloc(city->homes,(n+1)*sizeof h));
    city->homes[n] = h;
    city->home_count = city->home_capacity = n+1;
    city->next_id = h.fish+1;
    city_house_occupy(city,h.at,h.id);
    return true;
}

// Houses and shops wherever the starter streets leave room, scattered over the town.
static void fill_town(void)
{
    static const Station shops[] = {GRILL,SHAKE_BAR,FREEZER};
    enum { CELLS = TOWN_SIZE*TOWN_SIZE };
    int homes = 0, stores = 0;
    for (int i = 0; i < CELLS; ++i) {
        int cell = (i*397+61)%CELLS, x = cell%TOWN_SIZE, y = cell/TOWN_SIZE;
        if (stores < 3 && add_shop(shops[stores],x,y)) ++stores;
        else if (homes < 14 && add_home(x,y)) ++homes;
    }
    CHECK(homes == 14 && stores == 3 && art_sync_civilians(&art,game.city,false));
}

/* ---- one tick of the town ------------------------------------------------- */

enum { MIDDAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

// The same order as in platform/loop.c. Whoever he holds is put back where they were,
// with the rest of their walk ahead of them. In the game the walkers would ask first.
static void tick(void)
{
    static Walker walker;
    CityHome home = {0};
    int who = flight.who, fish = flight.home;
    float weight = who >= 0 ? game.gait[who].weight : 0;
    if (who >= 0) walker = game.walkers[who];
    if (fish >= 0) home = game.city->homes[fish];
    ++game.clock.ticks;
    jelly_step(&game,1);
    mood_step(&game,1);
    animate_steps(&game,1);
    city_street_step(game.city,1,false);
    if (king_holds(&flight,who,-1)) {
        game.walkers[who] = walker;
        game.gait[who].step = (Vector2){0};
        game.gait[who].speed = 0;
        game.gait[who].weight = fmaxf(0,weight-.16f);
    }
    if (king_holds(&flight,-1,fish)) game.city->homes[fish] = home;
    if (here) king_step(&flight,&game);
}

static void ticks(int n) { while (n-- > 0) tick(); }

/* ---- drawing -------------------------------------------------------------- */

static KingPose posture(void)
{
    return king_pose(&flight,0,(game.clock.ticks%36000)/(float)SIM_HZ,night_amount(game.sky_ticks));
}

static Rectangle victim_box(void)
{
    if (flight.who >= 0) return resident_box(&game,flight.who);
    const CityHome *h = city_home(game.city,flight.home);
    float z = zoom_scale(game.camera.zoom), w = civilian_width(h->look)*z;
    Vector2 at = civilian_position(h), foot = civilian_foot(h->look,h->left);
    at = cell_screen(game.camera,at.x,at.y);
    return (Rectangle){at.x-w*foot.x,at.y-78*z,w,78*z};
}

static void draw_strike(const KingPose *pose, Vector2 lip, float z)
{
    if (flight.state == KING_WINDUP && pose->charge > .35f) {
        // Sparks jump between the tentacles while he gathers himself.
        int n = flight.ticks/3;
        Vector2 a = king_tip(look,pose,n), b = king_tip(look,pose,n+2+n%3);
        draw_bolt((Vector2){lip.x+a.x*z,lip.y+a.y*z},(Vector2){lip.x+b.x*z,lip.y+b.y*z},2.2f*z,(unsigned)n*7+1);
    }
    if (flight.state != KING_STRIKE) return;
    Rectangle box = victim_box();
    Vector2 hit = {box.x+box.width*.5f,box.y+box.height*.2f};
    Vector2 tip = king_tip(look,pose,king_near_arm(look,pose,-flight.side));
    tip = (Vector2){lip.x+tip.x*z,lip.y+tip.y*z};
    draw_bolt(tip,hit,7.5f*z*(1-.35f*flight.ticks/BOLT_TICKS),(unsigned)flight.ticks/3+3);
    // One short, local flash at either end. Never the whole screen.
    float flash = fmaxf(0,1-flight.ticks/7.f);
    if (flash <= 0) return;
    begin_glow();
    glow_at(&art,hit,95*z,95*z,(Color){150,246,255,255},.85f*flash);
    EndBlendMode();
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    unsigned char c = (unsigned char)(255*flash);
    Color white = {c,c,c,c};
    draw_part(&king_art,STAR,tip,(Vector2){21.3f,21.3f},(Vector2){3.1f*z,3.1f*z},12,white);
    draw_part(&king_art,STAR,hit,(Vector2){21.3f,21.3f},(Vector2){2.3f*z,2.3f*z},-18,white);
    EndBlendMode();
}

static void draw_world(void)
{
    float z = zoom_scale(game.camera.zoom);
    KingPose pose = posture();
    Vector2 ground = cell_screen(game.camera,flight.at.x,flight.at.y);
    Vector2 lip = {ground.x,ground.y-flight.height*z};
    ClearBackground((Color){10,52,72,255});
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    if (here) king_shadow(&art,ground,z,(1-pose.night)*opacity);
    draw_town(&game,&art);
    if (!here) return;
    if (flight.struck >= 0) draw_zap_effects(&art,victim_box(),flight.struck);
    king_light(&art,look,&pose,ground,lip,z,opacity);
    draw_king(&king_art,&art,&pose,lip,z,opacity);
    draw_strike(&pose,lip,z);
}

static void prepare(void)
{
    viewport_fit(VIEW_W,VIEW_H);
    bool hit = here && flight.struck >= 0;
    zapped = (Zapped){hit ? flight.who : -1,hit ? flight.home : -1,flight.struck};
    pose_actors(&game,&art);
    KingPose pose = posture();
    if (here) pose_king(&king_art,look,&pose);
}

static Image shoot(Vector2 at, int zoom, int sky)
{
    game.camera = (TownCamera){project(at.x,at.y),zoom};
    game.sky_ticks = sky;
    prepare();
    BeginDrawing();
    draw_world();
    rlDrawRenderBatchActive();
    Image image = LoadImageFromScreen();
    EndDrawing();
    CHECK(image.width == VIEW_W && image.height == VIEW_H);
    return image;
}

static void keep(Image image, const char *folder, const char *name)
{
    CHECK(ExportImage(image,TextFormat("%s/%s.png",folder,name)));
    UnloadImage(image);
}

// Cut a panel out around the middle of a picture and give it a caption.
static void panel(Image *sheet, Image shot, Rectangle to, float lift, const char *caption)
{
    Rectangle from = {(shot.width-to.width)*.5f,(shot.height-to.height)*.5f-lift,to.width,to.height};
    ImageDrawImageRec(sheet,shot,from,(Vector2){to.x,to.y},WHITE);
    UnloadImage(shot);
    ImageDrawRectangleLinesEx(sheet,to,2,(Color){10,52,72,255});
    if (!caption) return;
    float size = 26;
    Vector2 text = MeasureTextEx(art.body,caption,size,0);
    ImageDrawRectangleRec(sheet,(Rectangle){to.x,to.y,text.x+22,text.y+10},(Color){10,52,72,255});
    ImageDrawTextEx(sheet,art.body,caption,(Vector2){to.x+11,to.y+5},size,0,WHITE);
}

/* ---- the scenes ----------------------------------------------------------- */

// Move a point on the ground by street pixels.
static Vector2 beside(Vector2 at, float dx, float dy)
{
    return (Vector2){at.x+dx/64+dy/32,at.y+dy/32-dx/64};
}

static const Vector2 crossing = {12.75f,21.5f};  // On the street, with calm sand behind it.
static const Vector2 open_spot = {24.5f,21.5f};  // Free sand by the bubble stand.

static void stand(int who, int fish, Vector2 at)
{
    if (who >= 0) {
        Walker *w = &game.walkers[who];
        w->cell = (Cell){(int)at.x,(int)at.y};
        w->position = at;
        w->remaining = 0;
        w->elapsed = w->duration = 0;
        w->rest = 30*SIM_HZ;
        w->left = false;
        game.neighbors[who] = w->cell;
    } else {
        CityHome *h = &game.city->homes[fish];
        h->cell = h->next = (Cell){(int)at.x,(int)at.y};
        h->rest = 30*SIM_HZ;
    }
}

// Already up there and on his way.
static void soar(KingLook which, Vector2 at, Vector2 goal, int warm)
{
    look = which;
    here = true;
    king_start(&flight,at,goal,97);
    flight.calm = 1<<20;
    for (int i = 0; i < warm; ++i) {
        king_step(&flight,&game);
        ++game.clock.ticks;
    }
}

// How far he is to the right of somebody, in street pixels.
static float gap(Vector2 them) { return project(flight.at.x,flight.at.y).x-project(them.x,them.y).x; }

// Let the small jellyfish swim out of the picture first.
static void wait_for_room(Vector2 at)
{
    for (int i = 0; i < 120*SIM_HZ; ++i) {
        bool room = true;
        for (int j = 0; j < TOWN_JELLIES; ++j) {
            Vector2 p = game.jellies.swimmers[j].position;
            room &= hypotf(p.x-at.x,p.y-at.y) > 7;
        }
        if (room) return;
        tick();
    }
}

static void picture_zap(const char *folder, KingLook which)
{
    static const struct { KingState state; int ticks, struck; const char *caption; } steps[8] = {
        {KING_HUNT,0,-1,"1 He picks somebody"}, {KING_WINDUP,14,-1,"2 Drawing breath"},
        {KING_WINDUP,35,-1,"3 Fully charged"}, {KING_STRIKE,2,-1,"4 Flash and bolt"},
        {KING_STRIKE,9,-1,"5 Bones"}, {KING_ROAM,0,44,"6 Black and smoking"},
        {KING_ROAM,0,91,"7 Shaking it off"}, {KING_ROAM,0,-2,"8 Walking on"}
    };
    Image sheet = GenImageColor(1920,1080,BLACK);
    here = false;
    wait_for_room(crossing);
    stand(SQUIDWARD,-1,crossing);
    soar(which,beside(crossing,390,-10),beside(crossing,92,-10),30);
    king_send(&flight,&game,SQUIDWARD,-1);
    while (gap(crossing) > 172) tick();
    for (int i = 0; i < 8; ++i) {
        if (steps[i].struck == -1) {
            while (flight.state != steps[i].state || flight.ticks < steps[i].ticks) tick();
        } else if (steps[i].struck > 0) while (flight.struck < steps[i].struck) tick();
        else {
            while (flight.struck >= 0) tick();
            game.walkers[SQUIDWARD].rest = 0;
            ticks(24);
        }
        panel(&sheet,shoot(beside(crossing,58,-168),3,MIDDAY),(Rectangle){i%4*480,i/4*540,480,540},0,steps[i].caption);
    }
    keep(sheet,folder,"3-zap");
}

// The same three moments for four very different bodies.
static void picture_zapped(const char *folder)
{
    static const int who[4] = {SPONGEBOB,SQUIDWARD,PEARL,-1}, frames[3] = {1,62,91};
    static const char *const names[3] = {"Bones","Soot","Shaking it off"};
    Image sheet = GenImageColor(1280,990,BLACK);
    for (int i = 0; i < 4; ++i) {
        Vector2 before = who[i] >= 0 ? game.walkers[who[i]].position : civilian_position(&game.city->homes[3]);
        stand(who[i],3,open_spot);
        for (int j = 0; j < 3; ++j) {
            here = true;
            king_start(&flight,(Vector2){-60,-60},(Vector2){-60,-60},1); // Far away.
            flight.who = who[i];
            flight.home = who[i] >= 0 ? -1 : 3;
            flight.struck = frames[j];
            panel(&sheet,shoot(open_spot,ZOOM_MAX,MIDDAY),(Rectangle){i*320,j*330,320,330},85,i ? NULL : names[j]);
        }
        stand(who[i],3,before);
    }
    here = false;
    keep(sheet,folder,"4-zapped");
}

static const char *const king_names[KING_LOOKS] = {"A  Pink, with Kevin's crown","B  See-through, with Neptune's crown"};

static void hover(KingLook which, Vector2 at)
{
    soar(which,at,beside(at,300,0),48);
    flight.at = at;
}

static void picture_versions(const char *folder, int sky, const char *name)
{
    Image sheet = GenImageColor(1280,720,BLACK);
    for (int i = 0; i < KING_LOOKS; ++i) {
        hover(i,(Vector2){14,21});
        panel(&sheet,shoot(beside(flight.at,0,-172),ZOOM_MAX,sky),(Rectangle){i*640,0,640,720},0,king_names[i]);
    }
    keep(sheet,folder,name);
}

// Both versions at the smallest zoom, by day and by night.
static void picture_far(const char *folder)
{
    Image sheet = GenImageColor(1280,720,BLACK);
    for (int i = 0; i < 2*KING_LOOKS; ++i) {
        hover(i%2,(Vector2){14,21});
        panel(&sheet,shoot(beside(flight.at,0,-120),ZOOM_MIN,i < 2 ? MIDDAY : NIGHT),
              (Rectangle){i%2*640,i/2*360,640,360},0,i < 2 ? king_names[i] : NULL);
    }
    keep(sheet,folder,"8-far-both");
}

// In front of a house, as usual and while the pointer is on him.
static void picture_faded(const char *folder, KingLook which)
{
    Image sheet = GenImageColor(1280,720,BLACK);
    hover(which,(Vector2){18.4f,18.2f});
    for (int i = 0; i < 2; ++i) {
        opacity = i ? .3f : 1;
        panel(&sheet,shoot(beside(flight.at,0,-150),ZOOM_MAX,MIDDAY),(Rectangle){i*640,0,640,720},0,
              i ? "Pointer on him, or building" : "As usual");
    }
    opacity = 1;
    keep(sheet,folder,"11-faded");
}

static const Color sand = {227,216,184,255};

// One beat of the bell from left to right, on plain sand.
static void picture_swim(const char *folder)
{
    enum { STEPS = 6, WIDE = VIEW_W/STEPS, TALL = 290 };
    Image sheet = GenImageColor(STEPS*WIDE,2*TALL,sand);
    game.sky_ticks = MIDDAY;
    for (int i = 0; i < KING_LOOKS; ++i) {
        hover(i,(Vector2){14,21});
        while (flight.phase > .2f) king_step(&flight,&game);
        for (int j = 0; j < STEPS; ++j) {
            while (flight.phase < j*2*PI/STEPS) {
                king_step(&flight,&game);
                ++game.clock.ticks;
            }
            KingPose pose = posture();
            pose_king(&king_art,look,&pose);
            BeginDrawing();
            ClearBackground(sand);
            draw_king(&king_art,&art,&pose,(Vector2){WIDE/2+14,TALL-112},1,1);
            rlDrawRenderBatchActive();
            Image shot = LoadImageFromScreen();
            EndDrawing();
            ImageDrawImageRec(&sheet,shot,(Rectangle){0,0,WIDE,TALL},(Vector2){j*WIDE,i*TALL},WHITE);
            UnloadImage(shot);
        }
    }
    keep(sheet,folder,"10-swim");
}

// Every resident and every small fish, straight from the sheet the town draws from.
static void picture_everybody(const char *folder)
{
    enum { COLUMNS = 13, ROWS = 6, WIDE = 148, TALL = 118 };
    static const int frames[2] = {1,62};
    Image sheet = GenImageColor(COLUMNS*WIDE,2*ROWS*TALL,sand);
    CityHome *home = game.city->homes;
    int usual = home->look;
    for (int i = 0; i < RESIDENT_COUNT+CIVILIAN_LOOKS; ++i) {
        bool fish = i >= RESIDENT_COUNT;
        home->look = fish ? i-RESIDENT_COUNT : usual;
        CHECK(art_sync_civilians(&art,game.city,false));
        for (int state = 0; state < 2; ++state) {
            zapped = (Zapped){fish ? -1 : i,fish ? 0 : -1,frames[state]};
            pose_actors(&game,&art);
            BeginDrawing();
            ClearBackground(sand);
            draw_zapped_cell(&art,(Vector2){WIDE/2,TALL-10},1);
            rlDrawRenderBatchActive();
            Image shot = LoadImageFromScreen();
            EndDrawing();
            ImageDrawImageRec(&sheet,shot,(Rectangle){0,0,WIDE,TALL},
                              (Vector2){i%COLUMNS*WIDE,(state*ROWS+i/COLUMNS)*TALL},WHITE);
            UnloadImage(shot);
        }
    }
    home->look = usual;
    CHECK(art_sync_civilians(&art,game.city,false));
    keep(sheet,folder,"9-everybody");
}

static void pictures(const char *folder, KingLook pick)
{
    ticks(6*SIM_HZ); // Let the streets fill.
    stand(-1,3,(Vector2){21.5f,22.5f}); // Not right behind his crown.
    hover(pick,(Vector2){14,21});
    Vector2 view = beside(flight.at,70,-110);
    keep(shoot(view,ZOOM_HOME,MIDDAY),folder,"1-roaming");
    keep(shoot(view,ZOOM_HOME,NIGHT),folder,"6-roaming-night");
    keep(shoot((Vector2){16,16},ZOOM_MIN,MIDDAY),folder,"5-far");
    picture_versions(folder,NIGHT,"2-versions");
    picture_versions(folder,MIDDAY,"7-versions-day");
    picture_far(folder);
    picture_faded(folder,pick);
    picture_swim(folder);
    picture_everybody(folder);
    picture_zapped(folder);
    picture_zap(folder,pick);
}

// Down the street, one cell after the other. The next hop is the last one in the route.
static void walk_street(int who, Cell from, int to)
{
    Walker *w = &game.walkers[who];
    stand(who,-1,(Vector2){from.x,from.y});
    w->rest = 0;
    w->duration = 24;
    for (int x = to; x > from.x; --x) w->route[w->remaining++] = (Cell){x,from.y};
}

// He comes in from the right, zaps somebody on their walk and drifts on into the
// evening, which falls much faster than in the game.
static void film(KingLook which)
{
    enum { FRAMES = 18*SIM_HZ, DUSK = 11*SIM_HZ, DARK = 14*SIM_HZ };
    Vector2 middle = beside(crossing,20,-130);
    ticks(6*SIM_HZ);
    stand(-1,3,(Vector2){21.5f,22.5f});
    wait_for_room(crossing);
    walk_street(SQUIDWARD,(Cell){5,21},19);
    soar(which,beside(crossing,690,-60),beside(crossing,200,0),0);
    // His way home, in place of the random one: over the glass dome and back across the town.
    const Vector2 stops[2] = {beside(crossing,-330,-70), beside(crossing,130,190)};
    int stop = -1;
    for (int i = 0; i < FRAMES; ++i) {
        tick();
        if (i == SIM_HZ) king_send(&flight,&game,SQUIDWARD,-1);
        if (flight.state == KING_STRIKE) stop = 0;
        else if (!stop && hypotf(flight.at.x-stops[0].x,flight.at.y-stops[0].y) < 2.2f) stop = 1;
        if (flight.state == KING_ROAM && stop >= 0) flight.goal = stops[stop];
        float late = fminf(1,fmaxf(0,i-DUSK)/(DARK-DUSK));
        Image frame = shoot(middle,ZOOM_HOME,MIDDAY+(int)(late*(NIGHT-MIDDAY)));
        ImageFormat(&frame,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        CHECK(fwrite(frame.data,4,VIEW_W*VIEW_H,stdout) == VIEW_W*VIEW_H);
        UnloadImage(frame);
        if (flight.state == KING_STRIKE && flight.ticks == 1) fprintf(stderr,"bolt at %.1f s\n",i/(float)SIM_HZ);
    }
}

// Nothing is drawn, so this takes a few seconds.
static void watch(void)
{
    int hits[RESIDENT_COUNT+1] = {0}, zaps = 0, lost = 0, away = 0, stuck = 0, longest = 0;
    KingState before = KING_ROAM;
    ticks(6*SIM_HZ);
    here = true;
    king_start(&flight,(Vector2){18,18},(Vector2){10,24},97);
    for (int i = 0; i < 180*60*SIM_HZ; ++i) {
        int who = flight.who;
        Vector2 stood = who >= 0 ? game.walkers[who].position : (Vector2){0};
        bool held = king_holds(&flight,who,-1);
        tick();
        if (held && king_holds(&flight,who,-1))
            CHECK(stood.x == game.walkers[who].position.x && stood.y == game.walkers[who].position.y);
        if (flight.state == KING_STRIKE && before != KING_STRIKE) {
            ++zaps;
            ++hits[flight.who >= 0 ? flight.who : RESIDENT_COUNT];
        }
        lost += flight.state == KING_ROAM && (before == KING_HUNT || before == KING_WINDUP);
        away += !town_land(&game,(Cell){(int)roundf(flight.at.x),(int)roundf(flight.at.y)});
        stuck = hypotf(flight.speed.x,flight.speed.y) < .05f ? stuck+1 : 0;
        longest = stuck > longest ? stuck : longest;
        before = flight.state;
    }
    printf("%d zaps in 180 minutes, %d given up, %.1f%% of the time outside the town, never still for more than %.1f s\n",
           zaps,lost,100.*away/(180*60*SIM_HZ),longest/(float)SIM_HZ);
    for (int i = 0; i < RESIDENT_COUNT; ++i) if (resident_available(&game,i)) printf("%s %d, ",resident_names[i],hits[i]);
    printf("small fish %d\n",hits[RESIDENT_COUNT]);
}

static int compare_times(const void *p, const void *q)
{
    double x = *(const double *)p, y = *(const double *)q;
    return (x > y)-(x < y);
}

// How much of the view he hides. Half see-through counts half.
static void coverage(void)
{
    for (int i = 0; i < KING_LOOKS; ++i) {
        hover(i,(Vector2){14,21});
        prepare();
        Image stage = LoadImageFromTexture(king_art.stage.texture);
        ImageFormat(&stage,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        double area = 0;
        for (int j = 0; j < stage.width*stage.height; ++j) area += ((Color *)stage.data)[j].a/255.;
        UnloadImage(stage);
        area /= UNIT*UNIT;
        printf("%s covers",king_names[i]);
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
            float z = zoom_scale(zoom);
            printf("  %.1f%% at %.0f%%",100*area*z*z/(VIEW_W*VIEW_H),100*z);
        }
        printf("\n");
    }
}

// Reading one pixel back waits for the GPU, so this is the cost of the whole frame.
static void timings(void)
{
    coverage();
    enum { FRAMES = 300, KINDS = 4 }; // Of each kind, taken in turns.
    static double ms[KINDS][FRAMES];
    static const char *const names[KINDS] = {"without","A","B","zapped resident"};
    ticks(6*SIM_HZ);
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; zoom += zoom ? 3 : 2) {
        for (int night = 0; night < 2; ++night) {
            for (int i = 0; i < KINDS*FRAMES; ++i) {
                int kind = i%KINDS;
                if (kind) soar(kind == 2,(Vector2){17,19},(Vector2){22,15},0);
                here = kind > 0;
                if (kind == 3) {
                    flight.at = (Vector2){-60,-60};
                    flight.who = SQUIDWARD;
                    flight.struck = 1;
                }
                game.camera = (TownCamera){project(17,17),zoom};
                game.sky_ticks = night ? NIGHT : MIDDAY;
                double from = GetTime();
                prepare();
                BeginDrawing();
                draw_world();
                rlDrawRenderBatchActive();
                free(rlReadScreenPixels(1,1));
                ms[kind][i/KINDS] = 1000*(GetTime()-from);
                EndDrawing();
            }
            printf("%3.0f%% %-5s",100*zoom_scale(zoom),night ? "night" : "day");
            for (int k = 0; k < KINDS; ++k) {
                qsort(ms[k],FRAMES,sizeof ms[k][0],compare_times);
                printf("  %s %.3f",names[k],ms[k][FRAMES/2]);
            }
            printf(" ms (medians)\n");
        }
    }
}

int main(int argc, char **argv)
{
    bool filming = argc == 3 && !strcmp(argv[1],"--film"), one = argc >= 7;
    if (argc != 2 && !filming && !one) {
        fprintf(stderr,"usage: %s FOLDER [NAME a|b X Y ZOOM [night]] | --film a|b | --time | --watch\n",argv[0]);
        return EXIT_FAILURE;
    }
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"King Jellyfish preview");
    CHECK(IsWindowReady() && GetRenderWidth() == VIEW_W && GetRenderHeight() == VIEW_H);
    CHECK(art_load(&art) && king_load(&king_art,TOWN_ASSETS "/desktop/king-jelly.png") &&
          zapped_load(&king_art,TOWN_ASSETS "/moves-in/characters/spongebob/obb/costumes/SpongeBob_Skeleton.png"));
    viewport_fit(VIEW_W,VIEW_H);
    stage();
    fill_town();
    flight.who = flight.home = flight.struck = -1;
    if (filming) film(argv[2][0] == 'b' ? GLASS_KING : PINK_KING);
    else if (one) {
        Vector2 at = {(float)atof(argv[4]),(float)atof(argv[5])};
        soar(argv[3][0] == 'b' ? GLASS_KING : PINK_KING,at,beside(at,300,0),40);
        flight.at = at;
        keep(shoot(beside(at,0,-150),atoi(argv[6]),argc > 7 ? NIGHT : MIDDAY),argv[1],argv[2]);
    } else if (!strcmp(argv[1],"--time")) timings();
    else if (!strcmp(argv[1],"--watch")) watch();
    else pictures(argv[1],PINK_KING);
    art_sync_civilians(&art,NULL,false);
    zapped_unload();
    king_unload(&king_art);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return EXIT_SUCCESS;
}
