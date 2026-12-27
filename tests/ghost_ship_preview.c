/* HEX-94, review only: a ghost ship over a full town, two captains and a scare.
 *
 *   ghost-ship-preview TOWN FOLDER             the review pictures
 *   ghost-ship-preview TOWN --film a|b FILE    a film as raw RGBA, 1280x720, 60 a second
 *   ghost-ship-preview TOWN --still a|b TICK ZOOM NAME [left]   one moment, as NAME.png
 *   ghost-ship-preview TOWN --time             cost of a frame with and without the ship
 *   ghost-ship-preview TOWN --check            clicks on the town below the ship
 *
 * TOWN is a copy of a saved town. It's only read. Built by name (EXCLUDE_FROM_ALL):
 * not a CTest, not part of the game and never installed. Hidden window, no audio
 * device, no saves. Captain a is the Flying Dutchman, b is Lord Poltergeist. */
#include "editor.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "render/flyby.h"
#include "render/homes.h"
#include "render/lighting.h"
#include "render/scenery.h"
#include "ui/widgets.h"

#include <stdlib.h>

// The game draws everything here. The preview only steps in at two places of the
// cast: where moods bend a pose, and where a resident is put on the street.
static void frighten(const Game *g, int who, const RigData *r, RigMatrix *pose);
#define rig_mood frighten
#define draw_actor draw_cast_actor
#include "render/actors.c"
#undef rig_mood
#undef draw_actor

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { NIGHT = 750*SIM_HZ };
typedef enum { DUTCHMAN, POLTERGEIST } Skipper;

static Game game;
static Art art;
static City *city;
static Flyby visit;
static Skipper skipper;

static Texture2D ship, dutchman, polter_skin, scared[RESIDENT_COUNT];
static RigData polter;
static RenderTexture2D polter_sheet;

static float now(void) { return visit.ticks-1+(float)game.clock.remainder; }

/* ---- the fright on the street ---------------------------------------------- */

static void frighten(const Game *g, int who, const RigData *r, RigMatrix *pose)
{
    Fright fright;
    if (!flyby_fright(&visit,who,(float)g->clock.remainder,&fright)) {
        rig_mood(g,who,r,pose);
        return;
    }
    // A street event keeps them in place (see tick). Leave its own pose out, and
    // use the wide-eyed face that onlookers of a stumble have. g is always &game.
    Encounters held = game.encounters;
    Mood mood = game.moods[who];
    game.encounters = (Encounters){0};
    game.moods[who].face = fright.scared || fright.frame < 0 ? FACE_CURIOUS : FACE_NORMAL;
    rig_mood(g,who,r,pose);
    game.encounters = held;
    game.moods[who] = mood;
    flyby_pose(r,pose,&fright);
}

void draw_actor(const Art *a, int slot, Rectangle box, bool left, Color tint)
{
    Fright f;
    if (slot >= RESIDENT_COUNT || !flyby_fright(&visit,slot,(float)game.clock.remainder,&f)) {
        draw_cast_actor(a,slot,box,left,tint);
        return;
    }
    float z = zoom_scale(game.camera.zoom);
    box.x += f.shiver*z;
    box.y -= f.hop*z;
    Texture2D face = scared[slot];
    if (!f.scared || !face.id) {
        draw_cast_actor(a,slot,box,left,tint);
        return;
    }
    // The supplied scared drawing, squeezed and stretched like the model.
    float h = box.height*f.stretch, w = box.width*(1+.6f*(1-f.stretch));
    Rectangle src = {0,0,left ? -face.width : face.width,face.height};
    DrawTexturePro(face,src,(Rectangle){box.x+box.width*.5f,box.y+box.height,w,h},
                   (Vector2){w*.5f,h},(left ? 1 : -1)*f.tilt*RAD2DEG,tint);
}

/* ---- a town at night -------------------------------------------------------- */

static void tick(void)
{
    mood_step(&game,1);
    animate_steps(&game,1);
    jelly_step(&game,1);
    city_street_step(city,1,false);
    ++game.clock.ticks;
    if (!visit.ticks) return;
    flyby_step(&visit,&game);
    // The game already has a way to stop a walker without losing their route.
    // Borrow a street event for it. This would be a kind of its own.
    static bool ahead; // The way they were walking.
    int who = visit.who;
    game.encounters = (Encounters){0};
    Fright f;
    if (who < 0 || !flyby_fright(&visit,who,1,&f)) return;
    game.encounters.kind = STREET_STUMBLE;
    game.encounters.lead = who;
    game.encounters.left = SIM_HZ;
    Walker *w = &game.walkers[who];
    if (visit.ticks == FLYBY_HUSH) ahead = w->left;
    w->left = f.turned ? !visit.left : ahead;
}

// Set somebody off along the streets, through these corners, after a pause.
static void walk(int who, const Cell *corners, int count, int pause)
{
    Walker *w = &game.walkers[who];
    static Cell path[TOWN_SIZE*TOWN_SIZE];
    int n = 0;
    Cell at = corners[0];
    for (int i = 1; i < count; ++i)
        while (at.x != corners[i].x || at.y != corners[i].y) {
            at.x += (corners[i].x > at.x)-(corners[i].x < at.x);
            at.y += (corners[i].y > at.y)-(corners[i].y < at.y);
            path[n++] = at;
        }
    unsigned seed = w->random;
    *w = (Walker){.cell=corners[0],.position={corners[0].x,corners[0].y},.random=seed,.rest=pause,.duration=20};
    w->remaining = n;
    for (int i = 0; i < n; ++i) w->route[n-1-i] = path[i];
    game.neighbors[who] = corners[count-1];
    game.gait[who] = (Gait){0};
}

static void stage(const char *town, int seconds)
{
    if (city) {
        art_sync_civilians(&art,NULL,false);
        city_free(city);
        city = NULL;
    }
    CHECK(city_slot_load(&city,town,1234));
    CHECK(art_sync_civilians(&art,city,false));
    game_init(&game);
    CHECK(city_attach(city,&game.day));
    game.city = city;
    game.mode = STORY;
    game.walk_seed = 1357;
    game.bubbles = false;
    game.sky_ticks = NIGHT;
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    visit = (Flyby){.who=-1};
    for (int i = 0; i < seconds*SIM_HZ; ++i) tick(); // Everybody steps out of their doors.
}

/* ---- the ship ---------------------------------------------------------------- */

// tools/ghost_ship.py describes the sheet.
enum { SHIP_W = 552, SHIP_H = 587, WHEEL_X = 2, WHEEL_Y = 222, WHEEL_W = 134, WHEEL_H = 208 };
enum { SHIP = 225 }; // Width on the street at 100%.
static const Vector2 keel = {290,500};
static const Color ghost_green = {87,255,140,255}; // The light of the Dutchman's statue.

static Vector2 on_screen(Flight f)
{
    Vector2 p = cell_screen(game.camera,f.at.x,f.at.y);
    p.y -= f.height*zoom_scale(game.camera.zoom);
    return p;
}

static void ship_layer(Flight s, Rectangle src, Vector2 at, Color tint)
{
    float k = SHIP*zoom_scale(game.camera.zoom)/SHIP_W;
    float x = s.left ? SHIP_W-at.x-src.width : at.x, middle = s.left ? SHIP_W-keel.x : keel.x;
    Vector2 p = on_screen(s);
    Rectangle dst = {p.x,p.y,src.width*k,src.height*k};
    if (s.left) src.width *= -1;
    DrawTexturePro(ship,src,dst,(Vector2){(middle-x)*k,(keel.y-at.y)*k},s.left ? -s.tilt : s.tilt,tint);
}

static void draw_ship(Flight s)
{
    float t = now();
    // The glow comes first out of the dark and is the last to go.
    float glow = fminf(1,1.7f*s.fade)*(.90f+.07f*sinf(t*.11f)+.03f*sinf(t*.47f));
    float hull = fmaxf(0,1.35f*s.fade-.35f);
    Color light = Fade(WHITE,glow), wood = Fade(bubble_tint(game.sky_ticks),hull);
    int step = (int)(5*s.path+t*.22f)%12;
    Vector2 wheel = {WHEEL_X,WHEEL_Y};
    Rectangle board = {(float)(step%3*WHEEL_W),(float)(step/3*WHEEL_H),WHEEL_W,WHEEL_H};
    ship_layer(s,(Rectangle){SHIP_W,0,SHIP_W,SHIP_H},(Vector2){0},light);
    board.x += 2*SHIP_W;
    ship_layer(s,board,wheel,light);
    board.x += 3*WHEEL_W;
    ship_layer(s,board,wheel,wood);
    ship_layer(s,(Rectangle){0,0,SHIP_W,SHIP_H},(Vector2){0},wood);
}

// The town's own soft light, added like a lamp's (spill in lighting.c).
static void shine(Vector2 p, float rx, float ry, Color color, float energy)
{
    Texture2D t = art.spill;
    if (energy <= .004f) return;
    DrawTexturePro(t,(Rectangle){0,0,t.width,t.height},(Rectangle){p.x-rx,p.y-ry,2*rx,2*ry},
                   (Vector2){0},0,ColorLerp(BLANK,color,energy));
}

static void begin_shine(void)
{
    rlSetBlendFactors(RL_ONE_MINUS_DST_COLOR,RL_ONE,RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM);
}

// Only the ground takes the bright part of a light. Buildings, plants and people
// stand in front of it (mask_light in lighting.c).
static void begin_ground(void)
{
    HomeView homes = scene_homes(&game,&art);
    Rectangle view = {0,0,VIEW_W,VIEW_H};
    float m = 24*zoom_scale(game.camera.zoom);
    rlDrawRenderBatchActive();
    rlColorMask(false,false,false,false);
    rlClearScreenBuffers();
    rlEnableDepthTest();
    BeginShaderMode(art.cast->cutout);
    rlPushMatrix();
    rlTranslatef(0,0,.5f);
    draw_light_blockers(&game,&art,view,MASK_STREET);
    draw_home_blockers(&game,&art,homes,(Rectangle){-m,-m,VIEW_W+2*m,VIEW_H+2*m},MASK_STREET);
    rlPopMatrix();
    EndShaderMode();
    rlColorMask(true,true,true,true);
    rlDisableDepthMask();
    free_home_view(homes);
    rlSetBlendFactorsSeparate(RL_ONE_MINUS_DST_COLOR,RL_ONE_MINUS_SRC_ALPHA,RL_ZERO,RL_ONE,RL_FUNC_ADD,RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
}

static void end_ground(void)
{
    EndBlendMode();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    rlDisableDepthTest();
}

/* ---- the captains -------------------------------------------------------------- */

enum { DUTCH_W = 232, DUTCH_H = 298, DUTCH_ROWS = 32 };
enum { TALL = 128 }; // Either captain, from the hat to the tail, on the street at 100%.

// One picture, drawn in rows so that the tail can wave and trail behind.
static void draw_dutchman(Captain c)
{
    static const Vector2 foot = {100,290}, chest = {112,150};
    float z = zoom_scale(game.camera.zoom), k = TALL*z*c.size/DUTCH_H, t = now();
    float side = c.flight.left ? -1 : 1, a = c.flight.tilt*DEG2RAD, co = cosf(a), si = sinf(a);
    float wide = 1-.55f*(c.stretch-1);
    Vector2 p = on_screen(c.flight);
    float dive = c.dive*c.dive;
    rlSetTexture(dutchman.id);
    rlBegin(RL_QUADS);
    for (int i = 0; i < DUTCH_ROWS; ++i)
        for (int j = 0; j < 4; ++j) {
            float v = (i+(j == 1 || j == 2))/(float)DUTCH_ROWS;
            bool right = (j >= 2) != c.flight.left;
            float tail = fmaxf(0,(v-.58f)/.42f);
            tail *= tail;
            float x = (right ? DUTCH_W : 0)-chest.x, y = v*DUTCH_H-chest.y;
            x = x*wide+tail*(15*sinf(5*v-t*.21f)-46*dive);
            y = y*c.stretch-tail*24*dive;
            float px = co*x-si*y+chest.x-foot.x, py = si*x+co*y-(foot.y-chest.y)*c.stretch;
            rlColor4ub(255,255,255,(unsigned char)(255*c.flight.fade*(.95f-.25f*tail)));
            rlTexCoord2f(right,v);
            rlVertex2f(p.x+side*px*k,p.y+py*k);
        }
    rlEnd();
    rlSetTexture(0);
}

enum { POLTER_SIDE = 1280, POLTER_FOOT = 1040, POLTER_TALL = 600 };
enum { POLTER_IDLE, POLTER_FLY, POLTER_GIMME, POLTER_SHAKE, POLTER_CHEER, POLTER_DENY, POLTER_ANGRY };
static float polter_scale;

// The model is posed about 2.3 times as large as it gets drawn, whatever the zoom,
// so that its outline comes out smooth.
static float polter_part(void) { return zoom_scale(game.camera.zoom)/zoom_scale(ZOOM_MAX); }

// His own clips, each from the tick it starts at, blended over a few ticks.
static void pose_poltergeist(void)
{
    static const struct { int from, clip; float frame, speed, last; } acts[] = {
        {0,POLTER_IDLE,0,1,1e6f}, {FLYBY_DIVE,POLTER_FLY,0,1.3f,1e6f},
        {FLYBY_HUSH+2,POLTER_GIMME,4,.7f,16}, {FLYBY_BOO-4,POLTER_GIMME,22,1.6f,52},
        {FLYBY_BOO+24,POLTER_CHEER,30,.8f,47}, {FLYBY_LEAVE,POLTER_FLY,0,1.3f,1e6f}
    };
    float t = now();
    int i = 0;
    while (i+1 < (int)(sizeof acts/sizeof *acts) && t >= acts[i+1].from) ++i;
    RigMatrix pose[48], before[48];
    rig_sample(&polter,acts[i].clip,fminf(acts[i].last,acts[i].frame+(t-acts[i].from)*acts[i].speed),pose);
    float in = i ? fminf(1,(t-acts[i].from)/6) : 1;
    if (in < 1) {
        rig_sample(&polter,acts[i-1].clip,
                   fminf(acts[i-1].last,acts[i-1].frame+(t-acts[i-1].from)*acts[i-1].speed),before);
        blend(&polter,before,pose,in*in*(3-2*in));
        memcpy(pose,before,sizeof pose);
    }
    Vector3 points[2048];
    float part = polter_part(), k = part*polter_scale;
    for (int j = 0; j < polter.vertices; ++j) {
        Vector3 p = vertex(&polter.points[j],pose);
        points[j] = (Vector3){part*POLTER_SIDE*.5f+k*p.x,part*POLTER_FOOT-k*p.y,-.5f+.09f*p.z};
    }
    begin_sheet(polter_sheet,art.cast->cutout);
    triangles(&polter,points,0,polter.body_triangles,polter_skin,false);
    EndShaderMode();
    end_sheet();
}

static void draw_poltergeist(Captain c)
{
    // He throws up his arms and his head, so he grows less and leans over more.
    float z = zoom_scale(game.camera.zoom), k = TALL*z*mix(c.size,1,.45f*c.boo)/POLTER_TALL;
    float w = POLTER_SIDE*k*(1-.55f*(c.stretch-1)), h = POLTER_SIDE*k*c.stretch;
    float rise = 380*k*c.stretch, side = POLTER_SIDE*polter_part();
    Vector2 p = on_screen(c.flight);
    float tilt = c.flight.tilt+14*c.boo;
    Rectangle src = {0,POLTER_SIDE-side,c.flight.left ? -side : side,-side};
    BeginShaderMode(art.cast->resolve);
    DrawTexturePro(polter_sheet.texture,src,(Rectangle){p.x,p.y-rise,w,h},
                   (Vector2){w*.5f,POLTER_FOOT*k*c.stretch-rise},
                   c.flight.left ? -tilt : tilt,Fade(WHITE,.96f*c.flight.fade));
    EndShaderMode();
}

/* ---- the reward ------------------------------------------------------------------ */

static void draw_reward(void)
{
    Flight r;
    if (!flyby_reward(&visit,(float)game.clock.remainder,&r)) return;
    bool coin = skipper == DUTCHMAN; // A tomato from the other one, to show both.
    Texture2D tex = coin ? art.ui[UI_COINS] : art.food[TOMATO];
    float z = zoom_scale(game.camera.zoom), t = now()-FLYBY_BOO;
    Color tint = bubble_tint(game.sky_ticks);
    Vector2 ground = cell_screen(game.camera,r.at.x,r.at.y);
    // Falling and lying there, like the coins on the street.
    float in = ease(t,64,76), size = 25*z*ease(t,3,10);
    Vector2 p = {ground.x,ground.y-r.height*z-size*.42f};
    float near = fmaxf(0,1-r.height/60);
    DrawEllipseV(ground,10*z*near,2.8f*z*near,Fade((Color){37,26,68,255},.33f*(1-in)));
    // Then a pickup like the others: its circle, bubble, rim and shine (pickups.c).
    float rim = fminf(32,18+8*z), grow = in*(1+.22f*sinf(PI*in));
    Vector2 q = {ground.x,ground.y-rim-5*z+2.5f*sinf(t*.083f)*in};
    p.x += (q.x-p.x)*in;
    p.y += (q.y-p.y)*in;
    if (in > 0) {
        float s = rim*grow;
        Color sea = ColorTint(UI_SEA,tint);
        DrawCircleV((Vector2){q.x,q.y+2},s+1,ColorAlpha(sea,.36f));
        DrawCircleV(q,s,ColorAlpha(ColorTint(UI_AQUA,tint),.75f));
        DrawRing(q,s-1,s+2,0,360,48,sea);
        Texture2D bubble = art.ui[UI_BUBBLE];
        DrawTexturePro(bubble,(Rectangle){0,0,bubble.width,bubble.height},(Rectangle){q.x-s,q.y-s,2*s,2*s},
                       (Vector2){0},0,ColorAlpha(tint,.82f));
        DrawRing(q,s-2,s,0,360,48,tint);
        DrawRing(q,s-7,s-4,207,250,10,tint);
        DrawCircleV((Vector2){q.x-s*.34f,q.y-s*.74f},s*.09f,tint);
    }
    float height = mix(size,2*.69f*rim,in), width = height*tex.width/tex.height;
    if (coin) width *= .19f+.81f*fabsf(cosf(r.tilt*DEG2RAD));
    DrawTexturePro(tex,(Rectangle){0,0,tex.width,tex.height},(Rectangle){p.x,p.y,width,height},
                   (Vector2){width*.5f,height*.5f},coin ? 0 : r.tilt,tint);
}

/* ---- pictures --------------------------------------------------------------------- */

static bool unlit; // Leave out the light on the ground.

// Everything of the visit, above the lit town.
static void draw_visit(void)
{
    if (!visit.ticks) return;
    float z = zoom_scale(game.camera.zoom), t = now(), alpha = (float)game.clock.remainder;
    Flight s = flyby_ship(&visit,alpha);
    Captain c = flyby_captain(&visit,alpha);
    Vector2 below = cell_screen(game.camera,s.at.x,s.at.y);
    Vector2 under = cell_screen(game.camera,c.flight.at.x,c.flight.at.y);
    float pulse = 1+.10f*sinf(t*.11f), low = fmaxf(0,1-c.flight.height/110)*c.flight.fade;
    // On the ground a little of the blue night gives way to it, as with lamps.
    Color ground = {ghost_green.r,ghost_green.g,ghost_green.b,77};
    if (!unlit) {
        begin_ground();
        shine(below,215*z,110*z,ground,.55f*s.fade*pulse);
        shine(under,(110+60*c.boo)*z,(56+30*c.boo)*z,ground,(.40f+.30f*c.boo)*low);
        end_ground();
    }
    begin_shine();
    shine(below,215*z,112*z,ghost_green,.13f*s.fade*pulse);
    shine(under,(96+50*c.boo)*z,(48+25*c.boo)*z,ghost_green,(.08f+.08f*c.boo)*low);
    EndBlendMode();
    draw_reward();
    draw_ship(s);
    if (c.flight.fade <= 0) return;
    if (c.boo > 0) {
        Vector2 heart = on_screen(c.flight);
        begin_shine();
        shine((Vector2){heart.x,heart.y-70*z*c.size},150*z,130*z,ghost_green,.42f*c.boo);
        EndBlendMode();
    }
    if (skipper == DUTCHMAN) draw_dutchman(c);
    else draw_poltergeist(c);
}

static void world(void)
{
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
}

static void paint(bool ghosts)
{
    viewport_fit(VIEW_W,VIEW_H);
    pose_actors(&game,&art);
    if (ghosts && visit.ticks && skipper == POLTERGEIST) pose_poltergeist();
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    world();
    if (ghosts) draw_visit();
    rlDrawRenderBatchActive();
}

static Image shoot(const char *caption, float x, float y)
{
    paint(true);
    Ui ui = {.art=&art,.draw=true};
    if (caption) ui_text(&ui,art.title,caption,(Vector2){x+.5f*ui_measure(art.title,caption,34).x,y},34,UI_CREAM);
    rlDrawRenderBatchActive();
    Image image = LoadImageFromScreen();
    EndDrawing();
    CHECK(image.width == VIEW_W && image.height == VIEW_H);
    return image;
}

// Somebody takes a stroll along the boardwalk and gets to this place at FLYBY_HUSH.
static const Vector2 spot = {41,30};

// The ship comes up from behind, so for the other direction they walk down.
static void stroll(int who, bool left)
{
    static const Cell ways[2][5] = {{{43,35},{41,35},{41,26},{44,26},{44,16}},
                                    {{44,26},{41,26},{41,34},{44,34},{44,29}}};
    walk(who,ways[left],5,FLYBY_HUSH-7*20);
    flyby_send(&visit,&game,who,left);
}

static void scene(const char *town, bool left)
{
    stage(town,left ? 8 : 11); // Nobody walks in front of the scare then.
    stroll(SPONGEBOB,left);
}

static void run_to(int ticks)
{
    while (visit.ticks && visit.ticks < ticks) tick();
}

// Put a place at this point of the window.
static void frame_at(Vector2 at, float x, float y, int zoom)
{
    Vector2 p = project(at.x,at.y);
    float z = zoom_scale(zoom);
    game.camera = (TownCamera){{p.x+(VIEW_W*.5f-x)/z,p.y+(VIEW_H*.5f-y)/z},zoom};
}

// The view a player could have: it follows the ship to the boardwalk and stays there.
static void frame_film(float ticks, int zoom)
{
    float u = ease(ticks,45,205), z = zoom_scale(zoom);
    frame_at(spot,760+(1-u)*370*z,545+(1-u)*290*z,zoom);
}

// Two frames per tick, as on a 60 Hz screen. ffmpeg reads them from a FIFO.
static void film(const char *town, const char *path)
{
    FILE *out = fopen(path,"wb");
    CHECK(out);
    scene(town,false);
    for (; visit.ticks; tick())
        for (int half = 0; half < 2; ++half) {
            game.clock.remainder = half*.5;
            frame_film(now(),3);
            Image frame = shoot(NULL,0,0);
            CHECK(frame.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            CHECK(fwrite(frame.data,4,VIEW_W*VIEW_H,out) == VIEW_W*VIEW_H);
            UnloadImage(frame);
        }
    game.clock.remainder = 0;
    CHECK(!fclose(out));
}

enum { GAP = 6 };

// A window of this size with the place at x, y in it, pasted into a sheet.
static void panel(Image *sheet, int column, int row, int w, int h, Vector2 at, float x, float y, int zoom,
                  const char *caption)
{
    float left = (VIEW_W-w)/2, top = (VIEW_H-h)/2;
    frame_at(at,left+x,top+y,zoom);
    Image shot = shoot(caption,left+16,top+h-32);
    ImageDrawImageRec(sheet,shot,(Rectangle){left,top,(float)w,(float)h},
                      (Vector2){(float)(column*(w+GAP)),(float)(row*(h+GAP))},WHITE);
    UnloadImage(shot);
}

static Image blank(int columns, int rows, int w, int h)
{
    return GenImageColor(columns*(w+GAP)-GAP,rows*(h+GAP)-GAP,(Color){10,30,44,255});
}

static Image captains(const char *town)
{
    enum { W = 634, H = 560 };
    static const int moments[] = {238,253};
    static const char *const names[] = {"A  Flying Dutchman","B  Lord Poltergeist"};
    Image all = blank(2,2,W,H);
    for (int i = 0; i < 2; ++i) {
        skipper = i ? POLTERGEIST : DUTCHMAN;
        scene(town,false);
        for (int j = 0; j < 2; ++j) {
            run_to(moments[j]);
            panel(&all,i,j,W,H,spot,430,505,ZOOM_MAX,j ? NULL : names[i]);
        }
    }
    return all;
}

static Image scare(const char *town)
{
    enum { W = 480, H = 600 };
    static const int moments[] = {176,207,236,247,253,284,316,374};
    Image all = blank(4,2,W,H);
    scene(town,false);
    for (int i = 0; i < 8; ++i) {
        run_to(moments[i]);
        const char number[] = {(char)('1'+i),0};
        panel(&all,i%4,i/4,W,H,spot,345,548,3,number);
    }
    return all;
}

// Does the fright suit everybody? The leap of each resident.
static Image everyone(const char *town)
{
    enum { W = 200, H = 270, ACROSS = 8 };
    Image all = blank(ACROSS,(RESIDENT_COUNT+ACROSS-1)/ACROSS,W,H);
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        stage(town,11);
        game.day.visits[who] = 0;
        game.day.work[who] = (IndoorJob){0};
        stroll(who,false);
        run_to(FLYBY_BOO+6);
        CHECK(visit.who == who);
        panel(&all,who%ACROSS,who/ACROSS,W,H,visit.spot,104,244,4,NULL);
    }
    return all;
}

static void save(Image image, const char *folder, const char *name)
{
    CHECK(ExportImage(image,TextFormat("%s/%s.png",folder,name)));
    UnloadImage(image);
}

static void load(void)
{
    char path[1024];
#define MEDIA(texture,file) do { \
    snprintf(path,sizeof path,"%s/assets/%s",GHOST_SOURCE,file); \
    texture = LoadTexture(path); \
    CHECK((texture).id); \
    SetTextureFilter(texture,TEXTURE_FILTER_BILINEAR); \
} while (0)
    MEDIA(ship,"desktop/ghost-ship.png");
    MEDIA(dutchman,"desktop/flying-dutchman.png");
    MEDIA(polter_skin,"moves-in/characters/lord-poltergeist/obb/parts/LordPoltergeist_S.png");
    MEDIA(scared[SPONGEBOB],"moves-in/characters/spongebob/obb/portraits/Portrait_Spongebob_Scared.png");
    MEDIA(scared[KRABS],"moves-in/characters/mr-krabs/obb/portraits/Portrait_MrKrabs_Scared.png");
#undef MEDIA
    snprintf(path,sizeof path,"%s/assets/desktop/rigs/poltergeist.rig",GHOST_SOURCE);
    CHECK(rig_load(&polter,path));
    polter_sheet = LoadRenderTexture(POLTER_SIDE,POLTER_SIDE);
    CHECK(IsRenderTextureValid(polter_sheet));
    SetTextureFilter(polter_sheet.texture,TEXTURE_FILTER_BILINEAR);
    // Hat to tail, resting: the same height as the Dutchman.
    RigMatrix pose[48];
    rig_sample(&polter,POLTER_IDLE,0,pose);
    float top = -INFINITY, bottom = INFINITY;
    for (int i = 0; i < polter.vertices; ++i) {
        float y = vertex(&polter.points[i],pose).y;
        top = fmaxf(top,y);
        bottom = fminf(bottom,y);
    }
    polter_scale = POLTER_TALL/(top-bottom);
}

static void pictures(const char *town, const char *folder)
{
    skipper = DUTCHMAN;
    scene(town,false);
    run_to(118);
    frame_at(flyby_ship(&visit,0).at,600,590,ZOOM_HOME);
    save(shoot(NULL,0,0),folder,"1-flyover");
    save(captains(town),folder,"2-captains");
    skipper = DUTCHMAN;
    save(scare(town),folder,"3-scare");
    // Everything mirrored, for the way to the lower left.
    scene(town,true);
    run_to(253);
    frame_at(spot,790,575,ZOOM_MIN);
    save(shoot(NULL,0,0),folder,"4-far");
    save(everyone(town),folder,"5-everyone");
}

/* ---- cost and clicks --------------------------------------------------------------- */

static int compare_times(const void *p, const void *q)
{
    double x = *(const double *)p, y = *(const double *)q;
    return (x > y)-(x < y);
}

// Reading one pixel back waits for the GPU, so this is the cost of the whole frame.
// The light needs a mask of the whole street here. The game has one already, so
// it's listed on its own. Frames are taken in turns and compared in pairs.
static void timings(const char *town)
{
    enum { FRAMES = 400, KINDS = 5 };
    static double ms[KINDS][FRAMES];
    static const char *const names[] = {"town","ship","its light","Dutchman","Poltergeist"};
    scene(town,false);
    for (int moment = 0; moment < 2; ++moment) {
        run_to(moment ? 252 : 118);
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
            frame_at(moment ? spot : flyby_ship(&visit,0).at,680,470,zoom);
            for (int i = 0; i < KINDS*FRAMES; ++i) {
                int kind = i%KINDS;
                bool act = visit.act;
                skipper = kind == 4 ? POLTERGEIST : DUTCHMAN;
                visit.act = act && kind > 2;
                unlit = kind != 2;
                double from = GetTime();
                paint(kind > 0);
                free(rlReadScreenPixels(1,1));
                ms[kind][i/KINDS] = 1000*(GetTime()-from);
                EndDrawing();
                visit.act = act;
            }
            // What each part adds: the ship to the town, the rest to the ship.
            for (int i = 0; i < FRAMES; ++i) {
                for (int k = KINDS-1; k > 1; --k) ms[k][i] -= ms[1][i];
                ms[1][i] -= ms[0][i];
            }
            printf("%s, zoom %d:",moment ? "scare" : "flyover",zoom);
            for (int k = 0; k < (moment ? KINDS : 3); ++k) {
                qsort(ms[k],FRAMES,sizeof ms[k][0],compare_times);
                printf("  %s %s%.2f",names[k],k ? "+" : "",ms[k][FRAMES/2]);
            }
            puts(" ms");
        }
    }
    unlit = false;
}

// The town below has to take clicks as if there was no ship. Compare every sixth
// pixel with the same moment of a town without a visit.
static int clicks(const char *town)
{
    enum { STEP = 6, ACROSS = VIEW_W/STEP, DOWN = VIEW_H/STEP };
    typedef struct { int object; CityId house; bool fish, scenery, crate; } Hit;
    static Hit hits[2][DOWN][ACROSS];
    static const int moments[] = {118,206,252};
    int wrong = 0;
    for (int i = 0; i < 3; ++i) {
        int below = 0, taken = 0;
        Rectangle away[2]; // They stand still for the ghost, and walk on without him.
        for (int ghosts = 0; ghosts < 2; ++ghosts) {
            scene(town,false);
            if (!ghosts) visit = (Flyby){.who=-1};
            for (int t = 1; t < moments[i]; ++t) tick();
            frame_film(moments[i]-1,3);
            paint(ghosts);
            EndDrawing();
            away[ghosts] = resident_box(&game,SPONGEBOB);
            for (int y = 0; y < DOWN; ++y)
                for (int x = 0; x < ACROSS; ++x) {
                    Vector2 p = {(x+.5f)*STEP,(y+.5f)*STEP};
                    SceneryHit hit;
                    Hit *h = &hits[ghosts][y][x];
                    *h = (Hit){.object=pick_object(&game,&art,p)};
                    h->house = pick_house(&game,&art,p,&h->fish);
                    h->scenery = pick_scenery(&game,&art,p,&hit);
                    h->crate = pick_clutter(&game,&art,p,&hit);
                }
        }
        Vector2 keel_at = on_screen(flyby_ship(&visit,0));
        float z = zoom_scale(game.camera.zoom);
        Rectangle hull = {keel_at.x-SHIP*z/2,keel_at.y-SHIP*z*.9f,SHIP*z,SHIP*z};
        for (int y = 0; y < DOWN; ++y)
            for (int x = 0; x < ACROSS; ++x) {
                Vector2 p = {(x+.5f)*STEP,(y+.5f)*STEP};
                const Hit *a = &hits[0][y][x], *b = &hits[1][y][x];
                if (CheckCollisionPointRec(p,away[0]) || CheckCollisionPointRec(p,away[1])) continue;
                if (CheckCollisionPointRec(p,hull)) {
                    ++below;
                    taken += b->object >= 0 || b->house || b->scenery || b->crate;
                }
                wrong += a->object != b->object || a->house != b->house || a->fish != b->fish ||
                         a->scenery != b->scenery || a->crate != b->crate;
            }
        printf("tick %d: %d of %d points on the ship hit something in the town below\n",moments[i],taken,below);
    }
    printf("%d of %d points answer differently\n",wrong,3*ACROSS*DOWN);
    return wrong;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr,"usage: %s TOWN FOLDER | --film a|b FILE | --still a|b TICK ZOOM NAME [left] | --time | --check\n",
                argv[0]);
        return EXIT_FAILURE;
    }
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Ghost ship preview");
    CHECK(IsWindowReady() && GetRenderWidth() == VIEW_W && GetRenderHeight() == VIEW_H);
    CHECK(art_load(&art));
    load();
    const char *town = argv[1], *what = argv[2];
    int result = EXIT_SUCCESS;
    if (!strcmp(what,"--film") && argc == 5) {
        skipper = argv[3][0] == 'b';
        film(town,argv[4]);
    } else if (!strcmp(what,"--still") && argc >= 7) {
        skipper = argv[3][0] == 'b';
        scene(town,argc > 7);
        run_to(atoi(argv[4]));
        frame_film(now(),atoi(argv[5]));
        save(shoot(NULL,0,0),".",argv[6]);
    } else if (!strcmp(what,"--time")) timings(town);
    else if (!strcmp(what,"--check")) result = clicks(town) ? EXIT_FAILURE : EXIT_SUCCESS;
    else pictures(town,what);
    art_sync_civilians(&art,NULL,false);
    UnloadTexture(ship);
    UnloadTexture(dutchman);
    UnloadTexture(polter_skin);
    UnloadTexture(scared[SPONGEBOB]);
    UnloadTexture(scared[KRABS]);
    UnloadRenderTexture(polter_sheet);
    rig_free(&polter);
    art_unload(&art);
    city_free(city);
    CloseWindow();
    return result;
}
