/* The pier the picture tests stage their rides on: a bought Story town with four
 * sections of boardwalk, looked at through a hidden window. A test includes this
 * once and stands in for the rules that keep the City's rides. */
#ifndef TOWN_TEST_PIER_H
#define TOWN_TEST_PIER_H

#include "editor.h"
#include "core/boardwalk.h"
#include "core/city_internal.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "render/homes.h"
#include "render/lighting.h"
#include "render/rides.h"

#include <math.h>
#include <rlgl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

/* ---- stand-ins for the rules ---------------------------------------------- */

static Ride placed[8];
static size_t total;
size_t city_ride_count(const City *city) { return city ? total : 0; }
const Ride *city_ride(const City *city, size_t index) { (void)city; return &placed[index]; }

/* ---- a pier to stand them on ----------------------------------------------- */

enum { MIDDAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

static Game game;
static Art art;

// a runs south along the shore and d away from it.
static inline Cell deck(int a, int d) { return (Cell){city_boardwalk(game.city).column*DAY_EDGE+d,STRIP_TOP+a}; }

static inline int free_lot(const FirstDay *day, int kind)
{
    for (int i = 0; i < LOT_COUNT; ++i)
        if (lot_kinds[i] == kind && !day_placed(day,i)) return i;
    return -1;
}

static inline void decorate(int kind, Cell c)
{
    CHECK(game.town.count < MAX_OBJECTS && town_at(&game.town,footprints,c) < 0 && !city_at(game.city,c));
    game.town.flipped[game.town.count] = false;
    game.town.objects[game.town.count++] = (Object){kind,c.x,c.y};
}

static inline void buy(int x, int y)
{
    CityQuote q;
    CHECK(city_quote(game.city,(Cell){x,y},&q) && city_purchase(game.city,q));
}

// The Sandbox starter streets as a fully bought Story town, with the main
// streets carried on to the shore and the four middle sections of the pier.
static inline void stage(void)
{
    if (game.city) city_free(game.city);
    game_init(&game);
    static Town plan, starter;
    plan = game.town;
    for (int i = 0; i < TOWN_SIZE; ++i) plan.paths[21][i] |= i > 31, plan.paths[i][20] = true;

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
    day->kitchen.coins = 1000000000;

    // An import checks that every lot was earned. Adopt an empty town with the
    // same land and then lay out the stage.
    static FirstDay staged, empty;
    staged = *day;
    day_init(&empty);
    empty.sectors = 0xffff;
    City *city = game.city = city_import(&empty,11);
    CHECK(city && city_attach(city,day));
    *day = staged;
    for (int i = 1; i < 5; ++i) buy(BOARDWALK_COLUMN,BOARDWALK_TOP+i);
    CHECK(city_boardwalk(city).owned == 0x1e);
    for (int a = DAY_EDGE; a < 5*DAY_EDGE; ++a)
        for (int d = 0; d < DAY_EDGE; ++d)
            if (city_obstacle(city,deck(a,d))) CHECK(city_clear(city,deck(a,d),0));
    story_neighbors(&game);
    for (int i = 0; i < extras; ++i) decorate(extra[i].kind,(Cell){extra[i].x,extra[i].y});
    total = 0;
}

static inline void stage_ride(RideKind kind, int a, int d, int facing)
{
    Ride r = {.id=game.city->next_id++,.kind=kind,.at=deck(a,d),.facing=facing};
    CHECK(city_dynamic_site(game.city,&game.town,r.at,ride_lot(kind,facing),0,false) == PLACE_OK);
    placed[total++] = r;
}

static inline void stage_home(int a, int d, int facing)
{
    City *city = game.city;
    size_t n = city->home_count;
    CityHome h = {.id=city->next_id,.fish=city->next_id+1,.at=deck(a,d),.facing=facing,.rent=HOUSE_RENT,
                  .appearance=27+31*(uint32_t)n,.random=1,.name=(int)n,.favorite=BURGER,.phase=HOUSE_INSIDE,
                  .look=city_next_fish_look(city)};
    CHECK(city_dynamic_site(city,&game.town,h.at,footprints[CIVILIAN_HOME],0,false) == PLACE_OK);
    CHECK(city->homes = realloc(city->homes,(n+1)*sizeof h));
    city->homes[n] = h;
    city->home_count = city->home_capacity = n+1;
    city->next_id = h.fish+1;
    city_house_occupy(city,h.at,h.id);
}

static inline void visitor(int who, float a, float d)
{
    Cell c = deck((int)a,(int)d);
    game.neighbors[who] = game.walkers[who].cell = c;
    game.walkers[who].position = (Vector2){c.x+d-(int)d,c.y+a-(int)a};
}

static inline void look(float a, float d, int zoom)
{
    Cell c = deck(0,0);
    game.camera = (TownCamera){project(c.x-.5f+d,c.y-.5f+a),zoom};
}

static inline void set_clock(double ticks)
{
    game.clock.ticks = (unsigned long long)ticks;
    game.clock.remainder = ticks-(double)game.clock.ticks;
}

static inline void draw_world(void)
{
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
}

static Viewport view;

static inline Image shot_on(void (*draw)(void), Color back)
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

static inline Image shot(void) { return shot_on(draw_world,BLACK); }

static inline int apart(Color a, Color b)
{
    int r = abs(a.r-b.r), g = abs(a.g-b.g), c = abs(a.b-b.b), m = r > g ? r : g;
    return m > c ? m : c;
}

typedef struct { int most; long over; } Difference;
static inline Difference compare(Image p, Image q, int allowed)
{
    Difference found = {0};
    const Color *a = p.data, *b = q.data;
    CHECK(p.width == q.width && p.height == q.height);
    for (int i = 0; i < p.width*p.height; ++i) {
        int step = apart(a[i],b[i]);
        if (step > found.most) found.most = step;
        found.over += step > allowed;
    }
    return found;
}

// What looks the same on black and on white is opaque.
enum { CLEAR, EDGES, OPAQUE };
static inline Image cover(void (*draw)(void))
{
    Image black = shot_on(draw,BLACK), white = shot_on(draw,WHITE);
    Color *p = black.data;
    const Color *q = white.data;
    for (int i = 0; i < black.width*black.height; ++i) {
        int step = apart(p[i],q[i]);
        p[i].a = !step ? OPAQUE : step == 255 ? CLEAR : EDGES;
    }
    UnloadImage(white);
    return black;
}

static inline Difference inside(Image mask, Image p, Image q, long *size)
{
    Difference found = {0};
    const Color *m = mask.data, *a = p.data, *b = q.data;
    *size = 0;
    for (int i = 0; i < mask.width*mask.height; ++i) {
        if (m[i].a != OPAQUE) continue;
        ++*size;
        int step = apart(a[i],b[i]);
        if (step > found.most) found.most = step;
        found.over += step > 0;
    }
    return found;
}

static int complaints;
static inline void listen(int level, const char *text, va_list args)
{
    if (level < LOG_WARNING) return;
    complaints += strncmp(text,"GLFW",4) != 0; // Not about the desktop.
    vfprintf(stderr,text,args);
    fputc('\n',stderr);
}

// raylib caps a new window at the monitor's size, but not a later change. The
// window system may answer several frames later.
static inline bool resize(int width, int height)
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

static inline void keep(Image image, const char *folder, const char *name)
{
    CHECK(ExportImage(image,TextFormat("%s/%s.png",folder,name)));
    UnloadImage(image);
}

static inline int compare_times(const void *p, const void *q)
{
    double x = *(const double *)p, y = *(const double *)q;
    return (x > y)-(x < y);
}

// Reading one pixel back waits for the GPU, so this is the cost of the whole frame.
static inline double frame_time(void)
{
    double from = GetTime();
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    draw_world();
    EndMode2D();
    free(rlReadScreenPixels(1,1));
    double spent = 1000*(GetTime()-from);
    EndDrawing();
    return spent;
}

#endif
