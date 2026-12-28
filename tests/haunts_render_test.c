/* Rusty Rickets, the ghosts and the Halloween lots (HEX-304).
 *
 *   haunts_render_test                    silent checks in a hidden window
 *   haunts_render_test --measure          reach, mouths and hands of the figures
 *   haunts_render_test --pictures FOLDER  review images
 *   haunts_render_test --clip FOLDER      frames for a film, 30 a second
 *
 * No audio device and no save files. Without a display only the checks that need
 * no window run, and CTest reports the test as skipped. */
#include "core/city_internal.h"
#include "core/outfits.h"
#include "core/streets.h"
#include "editor.h"
#include "render/civilian.h"
#include "render/haunts.c"
#include "render/homes.h"
#include "render/lighting.h"
#include "ui/widgets.h"

#include <limits.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

/* ---- stand-ins for the event ----------------------------------------------- */

static Haunt cast[H_GUESTS];
static int total;
static Texture2D served;
int haunt_count(const Game *g) { (void)g; return total; }
Haunt haunt_at(const Game *g, int index) { (void)g; return cast[index]; }
Texture2D haunt_dish(const Game *g, const Art *art, int index) { (void)g; (void)art; (void)index; return served; }

/* ---- the models ---------------------------------------------------------------- */

typedef struct { float left, top, right, bottom; } Reach;

// A pose as draw_rig() lays it out, in pixels at 100% zoom from the feet.
static void lay_out(const RigData *r, const RigMatrix *pose, Vector3 points[2048])
{
    for (int i = 0; i < r->vertices; ++i) {
        const RigVertex *v = &r->points[i];
        float p[2] = {0};
        for (int j = 0; j < 4; ++j)
            for (int axis = 0; axis < 2; ++axis)
                for (int k = 0; k < 4; ++k) p[axis] += pose[v->joints[j]].m[axis][k]*v->local[j][k];
        points[i] = (Vector3){unit*p[0],-unit*p[1],0};
    }
}

static Reach reach(const RigData *r, int clip)
{
    Reach m = {INFINITY,INFINITY,-INFINITY,-INFINITY};
    for (int f = 0; f < 2*r->clips[clip].count; ++f) {
        RigMatrix pose[48];
        Vector3 points[2048];
        rig_sample(r,clip,.5f*f,pose);
        lay_out(r,pose,points);
        for (int i = 0; i < 3*r->body_triangles; ++i) {
            const Vector3 p = points[r->indices[i]];
            m = (Reach){fminf(m.left,p.x),fminf(m.top,p.y),fmaxf(m.right,p.x),fmaxf(m.bottom,p.y)};
        }
    }
    return m;
}

typedef struct { Vector2 hand, mouth; float gap; } Bite;
static Bite bite(const RigData *r, HauntKind kind, HauntMeal meal, int clip, float frame)
{
    RigMatrix pose[48];
    Vector3 points[2048];
    rig_sample(r,clip,frame,pose);
    lay_out(r,pose,points);
    Bite b = {card(r,points,serving(kind,meal)),lips(r,pose,kind),0};
    b.gap = hypotf(b.hand.x-b.mouth.x,b.hand.y-b.mouth.y);
    return b;
}

static void measure(const Cast *models)
{
    static const char *const names[CLIPS] = {"idle","walk","angry","eat","drink","angry walk"};
    for (int k = 0; k < HAUNT_KINDS; ++k) {
        const RigData *r = &models->haunts[k];
        printf("%s, %d joints, %d corners, %d triangles\n",haunts[k].name,r->bones,r->vertices,r->triangles);
        for (int c = 0; c < CLIPS; ++c) {
            const Reach m = reach(r,c);
            const Bite b = bite(r,k,c == DRINK ? HAUNT_DRINKS : HAUNT_EATS,c,0);
            printf("  %-10s %3d frames, x %6.1f..%5.1f, y %6.1f..%5.1f, mouth (%.1f, %.1f), right hand (%.1f, %.1f)\n",
                   names[c],r->clips[c].count,m.left,m.right,m.top,m.bottom,b.mouth.x,b.mouth.y,b.hand.x,b.hand.y);
        }
        for (int meal = HAUNT_EATS; meal <= HAUNT_DRINKS; ++meal) {
            printf("  %s, hand to mouth:",meal == HAUNT_EATS ? "eats" : "drinks");
            for (int f = 0; f < haunt_meal_ticks(k,meal); f += 3)
                printf(" %d:%.0f",f,bite(r,k,meal,meal == HAUNT_EATS ? EAT : DRINK,f).gap);
            printf("\n");
        }
    }
}

/* ---- checks without a window ------------------------------------------------ */

// The aura samples up to 13 px around a figure.
enum { RIM = 14 };

// How far any corner goes from one frame to the next. The last leads to the first.
static float stride(const RigData *r, int clip, int frame)
{
    RigMatrix a[48], b[48];
    Vector3 from[2048], to[2048];
    rig_sample(r,clip,frame,a);
    rig_sample(r,clip,frame+1,b);
    lay_out(r,a,from);
    lay_out(r,b,to);
    float most = 0;
    for (int i = 0; i < 3*r->body_triangles; ++i) {
        const int j = r->indices[i];
        most = fmaxf(most,hypotf(from[j].x-to[j].x,from[j].y-to[j].y));
    }
    return most;
}

static void clips(const Cast *models)
{
    static const int loops[] = {IDLE,WALK,ANGRY,ANGRY_WALK};
    for (int k = 0; k < HAUNT_KINDS; ++k) {
        const RigData *r = &models->haunts[k];
        for (int c = 0; c < CLIPS; ++c) {
            const Reach m = reach(r,c);
            CHECK(m.left > RIM-WIDE/2 && m.right < WIDE/2-RIM && m.top > RIM-BASE && m.bottom < TALL-BASE-RIM);
        }
        for (int i = 0; i < 4; ++i) {
            const int last = r->clips[loops[i]].count-1;
            float most = 0;
            for (int f = 0; f < last; ++f) most = fmaxf(most,stride(r,loops[i],f));
            CHECK(stride(r,loops[i],last) < most);
        }
    }
}

// A meal lasts as long as its clip, and the hand is at the mouth when it closes.
static void meals(const Cast *models)
{
    for (int k = 0; k < HAUNT_KINDS; ++k) {
        const RigData *r = &models->haunts[k];
        CHECK(!haunt_meal_ticks(k,HAUNT_NO_MEAL));
        CHECK(haunt_meal_ticks(k,HAUNT_EATS) == r->clips[EAT].count);
        CHECK(haunt_meal_ticks(k,HAUNT_DRINKS) == r->clips[DRINK].count);
        float nearest = INFINITY;
        for (int f = 0; f < r->clips[EAT].count; ++f) nearest = fminf(nearest,bite(r,k,HAUNT_EATS,EAT,f).gap);
        const float gap = bite(r,k,HAUNT_EATS,EAT,haunt_bite_tick(k)-1).gap;
        CHECK(gap < 24 && gap < nearest+9);
    }
}

// Test both sides, every half-tick, and all 30 starting idle phases for
// Slasher. His meal must leave the wheels, pedals and raised mask alone.
static void guest_meals(const Cast *models)
{
    for (int k = H_JENKINS_GUEST; k < H_GUESTS; ++k) {
        const RigData *r = &models->haunts[k];
        int samples = 0;
        float width = 0, top = 0, bottom = 0;
        for (int start = 0; start < (k == H_SLASHER_GUEST ? r->clips[IDLE].count : 1); ++start)
            for (int i = 0; i < 400; ++i) {
                bool drink = (i/100)&1;
                int frame = i%100/2;
                Haunt h = {.kind=k,.left=i>=200,.meal=drink ? HAUNT_DRINKS : HAUNT_EATS,.ticks=frame};
                SimClock clock = {.ticks=start+frame,.remainder=(i&1)*.5};
                RigMatrix pose[48];
                Vector3 points[2048];
                strike(r,&h,clock,pose);
                lay_out(r,pose,points);
                for (int v = 0; v < r->vertices; ++v) {
                    float x = points[v].x*scale_of(k)/unit;
                    float y = (points[v].y/unit+floor_of(k))*scale_of(k);
                    CHECK(isfinite(x) && isfinite(y));
                    width = fmaxf(width,fabsf(x));
                    top = fmaxf(top,-y);
                    bottom = fmaxf(bottom,y);
                }
                if (k == H_SLASHER_GUEST) {
                    RigMatrix idle[48];
                    rig_sample(r,IDLE,looping(r,IDLE,clock),idle);
                    for (int j = 0; j < r->bones; ++j)
                        if (!strncmp(r->names[j],"BN_BIKE_",8) || !strncmp(r->names[j],"BN_EYE_MASK_",12))
                            CHECK(!memcmp(idle+j,pose+j,sizeof *pose));
                    static const char *const mouths[] = {"BN_MOUTH_FROWN","BN_MOUTH_YELL","BN_MOUTH_CHEW",
                                                          "BN_MOUTH_SLURP","BN_MOUTH_SMILE"};
                    int expected = drink ? (frame < 4 ? 0 : frame < 29 ? 3 : frame < 45 ? 4 : 0) :
                        (frame < 3 ? 0 : frame < 7 ? 1 : frame < 14 ? 2 : frame < 19 ? 1 :
                         frame < 25 ? 2 : frame < 45 ? 4 : 0);
                    for (int j = 0; j < 5; ++j) {
                        int bone = rig_joint(r,mouths[j]);
                        CHECK(bone >= 0);
                        CHECK((pose[bone].m[2][3] > pose[rig_joint(r,"BN_HEAD")].m[2][3]) == (j == expected));
                    }
                }
                ++samples;
            }
        CHECK(width < WIDE/2 && top < BASE && bottom < TALL-BASE);
        printf("%s: %d meal poses, |x| <= %.2f, y up [%.2f, %.2f]\n",haunts[k].name,samples,width,-bottom,top);
    }
}

/* ---- a street to haunt ------------------------------------------------------ */

enum { MIDDAY = 300*SIM_HZ, DUSK = 598*SIM_HZ, NIGHT = 750*SIM_HZ };

static Game game;
static Art art;

static City *city;

static int free_lot(const FirstDay *day, int kind)
{
    for (int i = 0; i < LOT_COUNT; ++i)
        if (lot_kinds[i] == kind && !day_placed(day,i)) return i;
    return -1;
}

// A Story town with its usual residents and an empty 32x32 plain. Their own
// houses stand far out of sight.
static void stage(void)
{
    city_free(city);
    city = NULL;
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
    for (int i = 0, plot = 3; i < plan.count; ++i) {
        const Object o = plan.objects[i];
        const Cell at = {o.x,o.y};
        const int lot = free_lot(day,o.kind);
        if (o.kind == KRUSTY_KRAB) day->opening[0] = at;
        else if (o.kind == CONE_HOME) day->opening[1] = at;
        else if (o.kind == SEED_SHOP) day->opening[2] = at;
        else if (o.kind == GARDEN && plot < DAY_OPENING) day->opening[plot++] = at;
        else if (lot >= 0) day->lots[lot] = at;
    }
    for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i)
        if (plan.paths[i/TOWN_SIZE][i%TOWN_SIZE] != starter.paths[i/TOWN_SIZE][i%TOWN_SIZE])
            day->paving[i/8] ^= (unsigned char)(1u << i%8);
    CHECK(day_town(day,&game.town));
    story_neighbors(&game);
    game.gary.visible = false;
    for (int i = 0; i < game.town.count; ++i) game.town.objects[i].x += 400;
    memset(game.town.paths,0,sizeof game.town.paths);
    for (int i = 0; i < RESIDENT_COUNT; ++i) game.walkers[i].position = (Vector2){400,i};
    total = 0;
}

static int place(int kind, int x, int y, int facing)
{
    Town *t = &game.town;
    Footprint f = oriented(footprints[kind],facing);
    CHECK(t->count < MAX_OBJECTS);
    for (int j = 0; j < f.h; ++j)
        for (int i = 0; i < f.w; ++i) CHECK(town_at(t,footprints,(Cell){x+i,y+j}) < 0 && !t->paths[y+j][x+i]);
    t->flipped[t->count] = facing;
    t->objects[t->count] = (Object){kind,x,y};
    return t->count++;
}

// An address in the City, which keeps its houses and fish on lists of their own.
static void settle(int kind, int facing, bool strolling)
{
    static FirstDay day;
    stage();
    day_init(&day);
    game.city = city = city_import(&day,13);
    CHECK(city);
    CityHome *h = city->homes = calloc(1,sizeof *h);
    CHECK(h);
    city->home_count = city->home_capacity = 1;
    CityId id = CITY_DYNAMIC;
    while (city_house_kind(id) != kind) id += 2;
    *h = (CityHome){.id=id,.fish=id+1,.at={strolling ? 400 : 16,16},.facing=facing,.rent=HOUSE_RENT,
                    .phase=strolling ? HOUSE_STROLL : HOUSE_INSIDE,.cell={16,16},.next={16,16},.left=facing & 1};
    CHECK(art_sync_civilians(&art,city,false));
}

static void visitor(int who, float x, float y, bool left)
{
    Walker *w = &game.walkers[who];
    game.neighbors[who] = w->cell = (Cell){(int)x,(int)y};
    w->position = (Vector2){x,y};
    w->left = left;
}

static Haunt *haunt(HauntKind kind, float x, float y, bool left, float moving)
{
    CHECK(total < H_GUESTS);
    cast[total] = (Haunt){.kind=kind,.x=x,.y=y,.left=left,.moving=moving,.opacity=1};
    return &cast[total++];
}

static void set_clock(double ticks)
{
    game.clock.ticks = (unsigned long long)ticks;
    game.clock.remainder = ticks-(double)game.clock.ticks;
}

static void look(float x, float y, int zoom) { game.camera = (TownCamera){project(x,y),zoom}; }

/* ---- drawing ------------------------------------------------------------------ */

static void draw_world(void)
{
    draw_landscape(&game,&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
}

static Viewport view;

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

/* ---- checks in a hidden window ------------------------------------------------ */

static int apart(Color a, Color b)
{
    int r = abs(a.r-b.r), g = abs(a.g-b.g), c = abs(a.b-b.b), m = r > g ? r : g;
    return m > c ? m : c;
}

typedef struct { int most; long over; } Difference;
static Difference compare(Image p, Image q, int allowed)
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

// Something on the stage by itself, to see which pixels it fills.
typedef struct { enum { LOT, VISITOR, GHOST, HOUSE, FISH } type; int index; } Piece;
static Piece subject;

static void draw_piece(void)
{
    const int i = subject.index;
    if (subject.type == GHOST) draw_haunt(&game,&art,&cast[i],WHITE);
    else if (subject.type == VISITOR) draw_actor(&art,i,resident_box(&game,i),game.walkers[i].left,WHITE);
    else if (subject.type == FISH) {
        HomeView homes = scene_homes(&game,&art);
        CHECK(homes.count == 1 && homes.items[0].fish);
        civilian_pose(&game,&art,homes.items[0],false);
        free_home_view(homes);
    } else {
        const bool own = subject.type == LOT;
        const Object o = own ? game.town.objects[i] : home_object(&city->homes[i]);
        const int facing = own ? game.town.flipped[i] : city->homes[i].facing;
        Texture2D t = facing & 2 ? art.rear[o.kind] : art.objects[o.kind];
        DrawTexturePro(t,(Rectangle){0,0,facing & 1 ? -t.width : t.width,t.height},
                       object_box(&game,&art,o,facing),(Vector2){0},0,WHITE);
    }
}

// What looks the same on black and on white is opaque.
enum { CLEAR, EDGES, OPAQUE };
static Image cover(Piece piece)
{
    subject = piece;
    Image black = shot_on(draw_piece,BLACK), white = shot_on(draw_piece,WHITE);
    Color *p = black.data;
    const Color *q = white.data;
    for (int i = 0; i < black.width*black.height; ++i) {
        int step = apart(p[i],q[i]);
        p[i].a = step < 3 ? OPAQUE : step == 255 ? CLEAR : EDGES;
    }
    UnloadImage(white);
    return black;
}

static void away(Piece p, int cells)
{
    if (p.type == GHOST) cast[p.index].x += cells;
    else if (p.type == VISITOR) game.walkers[p.index].position.x += cells;
    else if (p.type == LOT) game.town.objects[p.index].x += cells;
    else {
        CityHome *h = &city->homes[p.index];
        h->at.x += cells;
        h->cell.x += cells;
        h->next.x += cells;
    }
}

typedef struct { long front, both; int most; long seen; } Overlap;

// What the one behind changes on the solid parts of the one in front.
static Overlap overlap(Piece front, Piece behind, int allowed)
{
    Image near = cover(front), far = cover(behind), with = shot();
    away(behind,200);
    Image without = shot();
    away(behind,-200);
    const Color *m = near.data, *n = far.data, *a = with.data, *b = without.data;
    Overlap found = {0};
    for (int i = 0; i < near.width*near.height; ++i) {
        if (m[i].a != OPAQUE) continue;
        ++found.front;
        found.both += n[i].a == OPAQUE;
        int step = apart(a[i],b[i]);
        if (step > found.most) found.most = step;
        found.seen += step > allowed;
    }
    UnloadImage(near);
    UnloadImage(far);
    UnloadImage(with);
    UnloadImage(without);
    return found;
}

static int kinds_at(int kind) { return haunted_building(kind) ? 4 : 2; }

// A lot with somebody on the line toward the viewer: farther away (-1), level with
// its middle, or nearer (1).
static Overlap filed(int kind, int facing, int row, int type, bool night)
{
    const Footprint f = oriented(footprints[kind],facing);
    const float r = row*(haunted_building(kind) ? .25f*(f.w+f.h) : .25f);
    const float x = 16+.5f*(f.w-1)+r, y = 16+.5f*(f.h-1)+r;
    stage();
    const Piece lot = {LOT,place(kind,16,16,facing)}, other = {type,type == GHOST ? 0 : SPONGEBOB};
    if (type == GHOST) haunt((kind-RIB_EYE+facing)%HAUNT_KINDS,x,y,facing & 1,0);
    else visitor(SPONGEBOB,x,y,facing & 1);
    game.sky_ticks = night ? NIGHT : MIDDAY;
    look(17,16,ZOOM_HOME);
    return row > 0 ? overlap(other,lot,10) : overlap(lot,other,10);
}

// The ghosts are see-through at any hour, Rusty only when he glows.
static bool sheer(HauntKind kind, bool night) { return kind < HAUNT_KINDS && (night || kind != HAUNT_RUSTY); }

// Whoever is nearer covers the other one. After dark nothing glows through a
// lot, and a lamp behind a resident only washes over him.
static void in_order(void)
{
    for (int kind = RIB_EYE; kind <= WITCH_CAULDRON; ++kind)
        for (int facing = 0; facing < kinds_at(kind); ++facing)
            for (int type = VISITOR; type <= GHOST; ++type)
                for (int night = 0; night < 2; ++night) {
                    for (int row = -1; row <= (type == GHOST ? 0 : -1); ++row) {
                        const Overlap o = filed(kind,facing,row,type,night);
                        CHECK(o.both > 60 && o.most <= 2);
                    }
                    const Overlap o = filed(kind,facing,1,type,night);
                    CHECK(o.both > 60);
                    if (type == GHOST && sheer(cast[0].kind,night)) CHECK(o.most > 8);
                    else CHECK(o.most < (night ? 60 : 3));
                }
}

// The same with the houses and fish of the City.
static void in_the_city(void)
{
    const Piece ghost = {GHOST,0};
    for (int kind = CIVILIAN_HOME; kind <= CIVILIAN_LAST; ++kind)
        for (int type = HOUSE; type <= (kind == CIVILIAN_HOME ? FISH : HOUSE); ++type)
            for (int i = 0; i < 24; ++i) {
                const int facing = i & 3, row = i/8-1;
                const bool night = i & 4;
                const float at = type == HOUSE ? 16.5f+row : 16+.3f*row;
                settle(kind,facing,type == FISH);
                haunt((kind-CIVILIAN_HOME+i)%HAUNT_KINDS,at,at,i & 2,0);
                game.sky_ticks = night ? NIGHT : MIDDAY;
                look(17,16,ZOOM_HOME);
                const Piece other = {type,0};
                const Overlap o = row > 0 ? overlap(ghost,other,10) : overlap(other,ghost,10);
                CHECK(o.both > 100 && (row > 0 && sheer(cast[0].kind,night) ? o.most > 8 : o.most <= 2));
            }
}

// Ghosts among themselves and with a resident.
static void passing(void)
{
    for (int k = 0; k < H_GUESTS; ++k)
        for (int type = VISITOR; type <= GHOST; ++type)
            for (int nearer = 0; nearer < 2; ++nearer) {
                stage();
                const Piece one = {GHOST,0}, other = {type,type == GHOST ? 1 : SPONGEBOB};
                const float r = nearer ? .3f : -.3f;
                haunt(k,16,16,false,0);
                if (type == GHOST) haunt((k+1)%HAUNT_KINDS,16+r,16+r,false,0);
                else visitor(SPONGEBOB,16+r,16+r,false);
                look(17,16,ZOOM_HOME);
                const Piece front = nearer ? other : one, behind = nearer ? one : other;
                for (int night = 0; night < 2; ++night) {
                    game.sky_ticks = night ? NIGHT : MIDDAY;
                    const Overlap o = overlap(front,behind,10);
                    const bool through = front.type == GHOST && sheer(cast[front.index].kind,night);
                    CHECK(o.both > 300 && (through ? o.most > 8 : o.most <= 2));
                }
            }
}

// How green a figure is, its size, and how much greener it makes its surroundings
// above its shadow. The last two in pixels of the 1280x720 view.
typedef struct { double inside, size, rim; } Glow;
static Glow glow(Piece p)
{
    Image mask = cover(p), with = shot();
    away(p,200);
    Image without = shot();
    away(p,-200);
    const Color *m = mask.data, *a = with.data, *b = without.data;
    const float ground = view.y+view.scale*(cell_screen(game.camera,16,16).y-24);
    Glow g = {0};
    double solid = 0, edges = 0;
    for (int i = 0; i < mask.width*mask.height; ++i) {
        if (m[i].a == OPAQUE) {
            g.inside += a[i].g;
            ++solid;
        } else if (m[i].a == EDGES) ++edges;
        else if (i/mask.width < ground) g.rim += a[i].g-b[i].g;
    }
    g.inside /= solid;
    g.size = (solid+.5*edges)/(view.scale*view.scale);
    g.rim /= view.scale*view.scale;
    UnloadImage(mask);
    UnloadImage(with);
    UnloadImage(without);
    return g;
}

static void after_dark(void)
{
    for (int k = 0; k <= HAUNT_KINDS; ++k) {
        const bool ghost = k < HAUNT_KINDS;
        const Piece p = {ghost ? GHOST : VISITOR,ghost ? 0 : SPONGEBOB};
        stage();
        if (ghost) haunt(k,16,16,false,0);
        else visitor(SPONGEBOB,16,16,false);
        look(16,16,ZOOM_HOME);
        const Glow day = glow(p);
        game.sky_ticks = NIGHT;
        const Glow night = glow(p);
        CHECK(!day.rim && (ghost ? night.rim > 10000 : !night.rim));
        CHECK(ghost ? night.inside > .8*day.inside : night.inside < .55*day.inside);
    }
}

// It shines wherever it drifts, and not only on the middle of a tile.
static void drifting(void)
{
    const Piece p = {GHOST,0};
    stage();
    haunt(HAUNT_GOOBER,16,16,true,1);
    game.sky_ticks = NIGHT;
    look(16,16,ZOOM_HOME);
    const double usual = glow(p).inside;
    for (int i = 1; i < 24; ++i) {
        cast[0].x = 16+.13f*i;
        cast[0].y = 16.7f-.07f*i;
        CHECK(fabs(glow(p).inside/usual-1) < .1);
    }
}

// An invisible ghost leaves no trace, a half visible one about half.
static void fading(void)
{
    for (int k = 0; k < HAUNT_KINDS; ++k)
        for (int night = 0; night < 2; ++night) {
            stage();
            if (k & 1) game.mode = SANDBOX; // Nobody else walks there.
            haunt(k,16,16,false,0);
            look(16,16,ZOOM_HOME);
            game.sky_ticks = night ? NIGHT : MIDDAY;
            Image mask = cover((Piece){GHOST,0}), shots[3];
            for (int i = 0; i < 3; ++i) {
                cast[0].opacity = .5f*i;
                shots[i] = shot();
            }
            total = 0;
            Image none = shot();
            CHECK(!compare(none,shots[0],0).most);
            const Color *m = mask.data, *a = none.data, *b = shots[1].data, *c = shots[2].data;
            double half = 0, full = 0;
            for (int i = 0; i < mask.width*mask.height; ++i) {
                if (m[i].a != OPAQUE) continue;
                half += apart(a[i],b[i]);
                full += apart(a[i],c[i]);
            }
            CHECK(half > .4*full && half < .7*full);
            for (int i = 0; i < 3; ++i) UnloadImage(shots[i]);
            UnloadImage(mask);
            UnloadImage(none);
        }
}

static int at(Image mask, Vector2 p)
{
    const int x = (int)p.x, y = (int)p.y;
    CHECK(x >= 0 && y >= 0 && x < mask.width && y < mask.height);
    return ((Color *)mask.data)[y*mask.width+x].a;
}

// Turned round, a figure is its own mirror image, with its hand and mouth.
static void turned(void)
{
    for (int k = 0; k < HAUNT_KINDS; ++k)
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
            stage();
            Haunt *h = haunt(k,16,16,false,0);
            h->meal = HAUNT_EATS;
            h->ticks = haunt_bite_tick(k)-1;
            look(16,16,zoom);
            const Vector2 foot = haunt_foot(&game,h);
            Image right = cover((Piece){GHOST,0});
            const Vector2 hand = haunt_hand(&game,&art,h), mouth = haunt_mouth(&game,&art,h);
            h->left = true;
            Image left = cover((Piece){GHOST,0});
            const Vector2 hand2 = haunt_hand(&game,&art,h), mouth2 = haunt_mouth(&game,&art,h);
            ImageFlipHorizontal(&left);
            CHECK(compare(right,left,0).most <= 1);
            CHECK(at(right,hand) == OPAQUE && at(right,mouth) == OPAQUE);
            CHECK(fabsf(hand.x+hand2.x-2*foot.x) < .01f && hand.y == hand2.y);
            CHECK(fabsf(mouth.x+mouth2.x-2*foot.x) < .01f && mouth.y == mouth2.y);
            UnloadImage(right);
            UnloadImage(left);
        }
}

// The middle of a building's brightest window, on the screen.
static Vector2 window(int lot)
{
    const Object o = game.town.objects[lot];
    Image light = LoadImageFromTexture(art.glass[o.kind]);
    ImageResize(&light,55,55);
    ImageBlurGaussian(&light,2);
    int best = 0;
    for (int i = 0; i < 55*55; ++i)
        if (GetImageColor(light,i%55,i/55).a > GetImageColor(light,best%55,best/55).a) best = i;
    UnloadImage(light);
    const Rectangle b = object_box(&game,&art,o,0);
    return (Vector2){b.x+(best%55+.5f)*b.width/55,b.y+(best/55+.5f)*b.height/55};
}

static void put_foot(Haunt *h, Vector2 p)
{
    const Vector2 o = cell_screen(game.camera,0,0), x = cell_screen(game.camera,1,0);
    const float across = (p.x-o.x)/(x.x-o.x), down = (p.y-o.y)/(x.y-o.y);
    h->x = .5f*(down+across);
    h->y = .5f*(down-across);
}

// How many pixels have just the dish's own color.
static long shown(Color plain)
{
    Image image = shot();
    long n = 0;
    for (int i = 0; i < image.width*image.height; ++i) n += apart(((Color *)image.data)[i],plain) < 4;
    UnloadImage(image);
    return n;
}

// A dish goes with the bite, a glass with the end of the meal.
static void servings(void)
{
    for (int k = 0; k < HAUNT_KINDS; ++k)
        for (int i = 0; i < 4; ++i) {
            const Color plain = i & 1 ? (Color){170,0,196,255} : MAGENTA;
            const HauntMeal meal = i & 2 ? HAUNT_DRINKS : HAUNT_EATS;
            const int end = meal == HAUNT_EATS ? haunt_bite_tick(k) : haunt_meal_ticks(k,meal);
            stage();
            Haunt *h = haunt(k,16,16,k & 1,0);
            h->meal = meal;
            h->ticks = end/2;
            look(16,16,ZOOM_HOME);
            game.sky_ticks = i & 1 ? NIGHT : MIDDAY;
            pose_haunts(&game,&art);
            const Rectangle b = haunt_dish_box(&game,&art,0);
            const float size = b.width*b.height*view.scale*view.scale;
            CHECK(size > 300 && fabsf(shown(plain)/size-1) < .15f);
            h->ticks = end;
            CHECK(!shown(plain));
            h->ticks = end/2;
            h->meal = HAUNT_NO_MEAL;
            CHECK(!shown(plain));
        }
}

// Neither a lit window nor another ghost shines through a dish in front of it. The
// lamps only wash over it, as over everybody in the street.
static void in_front_of_light(void)
{
    static const int behind[] = {-1,RIB_EYE,BAKERY,JUICE_BAR}, hours[] = {MIDDAY,DUSK,NIGHT};
    for (int k = 0; k < H_GUESTS; ++k)
        for (int i = 0; i < 12; ++i) {
            const int kind = behind[i/3];
            stage();
            Haunt *h = haunt(k,16,16,i & 1,0);
            h->meal = HAUNT_EATS;
            h->ticks = haunt_bite_tick(k)/2;
            look(16,16,ZOOM_HOME);
            game.sky_ticks = hours[i%3];
            pose_haunts(&game,&art);
            const Vector2 foot = haunt_foot(&game,h);
            const Rectangle b = haunt_dish_box(&game,&art,0);
            const Vector2 middle = {b.x+.5f*b.width-foot.x,b.y+.5f*b.height-foot.y};
            Piece other = {GHOST,1};
            if (kind < 0) put_foot(haunt((k+1)%HAUNT_KINDS,16,16,false,0),(Vector2){foot.x+middle.x,foot.y-8});
            else {
                // At dusk the lights come on in an order that follows the lots' numbers.
                for (int j = 0; j < k; ++j) place(GRAVESTONE_2,2*j,30,0);
                other = (Piece){LOT,place(kind,16,16,0)};
                const Vector2 pane = window(other.index);
                put_foot(h,(Vector2){pane.x-middle.x,pane.y-middle.y});
            }
            Image with = shot();
            away(other,200);
            Image without = shot();
            const Rectangle at = haunt_dish_box(&game,&art,0);
            const float s = view.scale;
            for (int y = (int)(view.y+s*at.y)+3; y < view.y+s*(at.y+at.height)-3; ++y)
                for (int x = (int)(view.x+s*at.x)+3; x < view.x+s*(at.x+at.width)-3; ++x)
                    CHECK(apart(GetImageColor(with,x,y),GetImageColor(without,x,y)) < 60);
            UnloadImage(with);
            UnloadImage(without);
        }
}

// Pointing at a figure draws a line around it and nothing on it. A house behind
// it can't be clicked through it, one in front of it can.
static void pointed_at(void)
{
    for (int k = 0; k < HAUNT_KINDS; ++k) {
        stage();
        haunt(k,16,16,k & 1,0);
        look(16,16,ZOOM_HOME);
        const Rectangle b = haunt_box(&game,&cast[0]);
        const Vector2 middle = {b.x+.5f*b.width,b.y+.5f*b.height};
        Image mask = cover((Piece){GHOST,0}), usual = shot();
        game.pointer = middle;
        Image lined = shot();
        game.panel = BUILD_PANEL;
        Image busy = shot();
        CHECK(!compare(usual,busy,0).most);
        const Color *m = mask.data, *p = usual.data, *q = lined.data;
        long around = 0;
        for (int i = 0; i < mask.width*mask.height; ++i) {
            const int step = apart(p[i],q[i]);
            if (m[i].a == OPAQUE) CHECK(step <= 2);
            else around += step > 30;
        }
        CHECK(around > 300);
        UnloadImage(mask);
        UnloadImage(usual);
        UnloadImage(lined);
        UnloadImage(busy);
        for (int nearer = 0; nearer < 2; ++nearer) {
            settle(CIVILIAN_HOME,0,false);
            const float at = nearer ? 17.1f : 16.2f;
            haunt(k,at,at,false,0);
            look(16,16,ZOOM_HOME);
            const Rectangle body = haunt_box(&game,&cast[0]);
            const Vector2 point = {body.x+.5f*body.width,body.y+.6f*body.height};
            CHECK(pick_house(&game,&art,point,NULL) == (nearer ? 0 : city->homes[0].id));
            away((Piece){GHOST,0},200);
            CHECK(pick_house(&game,&art,point,NULL) == city->homes[0].id);
        }
    }
}

static Image sheet(double ticks)
{
    set_clock(ticks);
    pose_haunts(&game,&art);
    Image image = LoadImageFromTexture(art.cast->haunt_sheet.texture);
    CHECK(image.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return image;
}

// How many pixels of a figure's cell changed. Its rim stays empty.
static long cell_change(Image last, Image next, int kind)
{
    const int w = SS*WIDE, h = SS*TALL, x0 = w*(kind%COLS), y0 = next.height-h*(kind/COLS+1), rim = SS*RIM;
    const Color *a = last.data, *b = next.data;
    long changed = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int i = (y0+y)*next.width+x0+x;
            if (x < rim || x >= w-rim || y < rim || y >= h-rim) CHECK(!b[i].a);
            changed += apart(a[i],b[i]) > 40 || abs(a[i].a-b[i].a) > 40;
        }
    return changed;
}

// Each clip runs on without a jump, also between two ticks.
static void loops(void)
{
    for (int act = 0; act < 4; ++act) {
        static const int played[] = {IDLE,WALK,ANGRY,ANGRY_WALK};
        stage();
        int longest = 0;
        for (int k = 0; k < HAUNT_KINDS; ++k) {
            haunt(k,16,16,false,act & 1)->anger = act/2;
            longest = (int)fmaxf(longest,art.cast->haunts[k].clips[played[act]].count);
        }
        long most[HAUNT_KINDS] = {0}, wrap[HAUNT_KINDS] = {0};
        Image last = sheet(0);
        for (int i = 1; i <= 2*longest; ++i) {
            Image next = sheet(.5*i);
            for (int k = 0; k < HAUNT_KINDS; ++k) {
                const int end = 2*art.cast->haunts[k].clips[played[act]].count;
                const long n = cell_change(last,next,k);
                if (i <= end-3) most[k] = n > most[k] ? n : most[k];
                else if (i <= end) wrap[k] = n > wrap[k] ? n : wrap[k];
            }
            UnloadImage(last);
            last = next;
        }
        UnloadImage(last);
        for (int k = 0; k < HAUNT_KINDS; ++k) CHECK(wrap[k] > 0 && wrap[k] <= most[k]);
    }
}

// The town's clock alone moves the figures and the brew.
static void clocked(void)
{
    for (int k = 0; k <= HAUNT_KINDS; ++k) {
        stage();
        if (k < HAUNT_KINDS) haunt(k,16,16,false,0);
        else place(WITCH_CAULDRON,16,16,0);
        look(16,16,ZOOM_HOME);
        game.sky_ticks = k & 1 ? NIGHT : MIDDAY;
        set_clock(31);
        Image first = shot();
        WaitTime(.05);
        for (int i = 0; i < 5; ++i) CHECK(!sim_advance(&game.clock,.02,true));
        Image paused = shot();
        CHECK(!compare(first,paused,0).most);
        CHECK(sim_advance(&game.clock,.1,false) == 3);
        Image later = shot();
        CHECK(compare(first,later,20).over > 30);
        set_clock(31);
        Image again = shot();
        CHECK(!compare(first,again,0).most);
        UnloadImage(first);
        UnloadImage(paused);
        UnloadImage(later);
        UnloadImage(again);
    }
}

// Bubbles rise over the rim of the cauldron at any hour, and nothing else moves.
static void brews(void)
{
    for (int facing = 0; facing < 2; ++facing)
        for (int night = 0; night < 2; ++night) {
            stage();
            const int i = place(WITCH_CAULDRON,16,16,facing);
            look(16,16,ZOOM_MAX);
            game.sky_ticks = night ? NIGHT : MIDDAY;
            const Rectangle b = object_box(&game,&art,game.town.objects[i],facing);
            Rectangle found = {INFINITY,INFINITY,-INFINITY,-INFINITY};
            set_clock(0);
            Image last = shot();
            long least = LONG_MAX;
            for (int t = 6; t <= 240; t += 6) {
                set_clock(t);
                Image next = shot();
                const Color *p = last.data, *q = next.data;
                long moved = 0;
                for (int j = 0; j < next.width*next.height; ++j) {
                    if (apart(p[j],q[j]) < 12) continue;
                    const float x = (j%next.width-b.x)/b.width, y = (j/next.width-b.y)/b.height;
                    found = (Rectangle){fminf(found.x,x),fminf(found.y,y),fmaxf(found.width,x),fmaxf(found.height,y)};
                    ++moved;
                }
                least = moved < least ? moved : least;
                UnloadImage(last);
                last = next;
            }
            UnloadImage(last);
            CHECK(least > 30 && found.x > .1f && found.width < .9f && found.y > -.15f && found.height < .25f);
        }
}

// A click lands on what's painted, in every facing, and beside it on the sand.
static void clicked(void)
{
    for (int kind = RIB_EYE; kind <= SUNKEN_SHIP; ++kind)
        for (int facing = 0; facing < kinds_at(kind); ++facing) {
            stage();
            const int i = place(kind,16,16,facing);
            look(16.5f,15.5f,ZOOM_MAX);
            Image mask = cover((Piece){LOT,i});
            const Color *m = mask.data;
            long solid = 0, missed = 0, wrong = 0;
            for (int y = 2; y < mask.height; y += 5)
                for (int x = 2; x < mask.width; x += 5) {
                    const int fill = m[y*mask.width+x].a;
                    if (fill == EDGES) continue;
                    const bool hit = pick_object(&game,&art,(Vector2){x+.5f,y+.5f}) == i;
                    solid += fill == OPAQUE;
                    missed += fill == OPAQUE && !hit;
                    wrong += fill == CLEAR && hit;
                }
            CHECK(solid > 80 && !missed && !wrong);
            UnloadImage(mask);
        }
}

// The cell outside a lot that the painted door opens to.
static Cell landing(Object house, int facing)
{
    const Footprint f = oriented(footprints[house.kind],facing);
    const Vector2 d = building_door(house,facing);
    const float x = d.x-house.x+.5f, y = d.y-house.y+.5f, gap[] = {f.w-x,f.h-y,x,y};
    int side = 0;
    for (int i = 1; i < 4; ++i)
        if (gap[i] < gap[side]) side = i;
    const Cell c = {house.x+(int)fminf(f.w-1,fmaxf(0,x)),house.y+(int)fminf(f.h-1,fmaxf(0,y))};
    return side == 0 ? (Cell){house.x+f.w,c.y} : side == 1 ? (Cell){c.x,house.y+f.h} :
           side == 2 ? (Cell){house.x-1,c.y} : (Cell){c.x,house.y-1};
}

// Doors open at the front edge of a lot, or at the far one if it shows its back.
// The tower of the Haunted Fish House is slimmer than its lot.
static void doors(void)
{
    for (int kind = RIB_EYE; haunted_building(kind); ++kind)
        for (int facing = 0; facing < 4; ++facing) {
            const Object house = {kind,16,16};
            const Footprint f = oriented(footprints[kind],facing);
            const Vector2 d = building_door(house,facing);
            const Cell at = landing(house,facing);
            CHECK(street_at_entrance(at,house,facing));
            // A back has one entrance. Streets don't lead to its other far edge.
            CHECK(!(facing & 2) || !street_at_entrance((Cell){at.y,at.x},house,facing));
            const float x = d.x-15.5f, y = d.y-15.5f;
            const float out = facing & 2 ? fmaxf(-x,-y) : fmaxf(x-f.w,y-f.h);
            CHECK(out > (kind == HAUNTED_FISH_HOUSE ? -.7f : -.25f) && out < .35f);
            CHECK(fminf(x,y) > -.35f && x < f.w+.35f && y < f.h+.35f);
        }
}

// The gold chevron in front of a preview marks the edge with the door.
static void chevrons(void)
{
    for (int kind = RIB_EYE; haunted_building(kind); ++kind)
        for (int facing = 0; facing < 4; ++facing) {
            stage();
            game.mode = SANDBOX;
            game.tool = PLACE;
            game.over_world = true;
            game.moving = -1;
            game.preview = (Object){kind,16,16};
            game.preview_flipped = facing;
            look(16,16,ZOOM_HOME);
            Image image = shot();
            const Color *p = image.data;
            Vector2 sum = {0};
            int gold = 0;
            for (int i = 0; i < image.width*image.height; ++i) {
                if (apart(p[i],(Color){255,221,77,255}) > 2) continue;
                sum.x += i%image.width;
                sum.y += i/image.width;
                ++gold;
            }
            CHECK(gold > 150);
            const Footprint f = oriented(footprints[kind],facing);
            const Vector2 door = building_door(game.preview,facing);
            const Vector2 middle = {15.5f+.5f*f.w,15.5f+.5f*f.h};
            const float u = (door.x-middle.x)/f.w, v = (door.y-middle.y)/f.h;
            const bool along = fabsf(u) > fabsf(v);
            const float way = copysignf(.5f,along ? u : v);
            const Vector2 edge = cell_screen(game.camera,middle.x+(along ? way*f.w : 0),middle.y+(along ? 0 : way*f.h));
            CHECK(hypotf(sum.x/gold-edge.x,sum.y/gold-edge.y) < 32);
            UnloadImage(image);
        }
}

static int complaints;
static void listen(int level, const char *text, va_list args)
{
    if (level < LOG_WARNING) return;
    complaints += strncmp(text,"GLFW",4) != 0; // Not about the desktop.
    vfprintf(stderr,text,args);
    fputc('\n',stderr);
}

// raylib caps a new window at the monitor's size, but not a later change. The
// window system may answer several frames later.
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

// Every window shows the same ghosts with the same glow, also at the very edge
// of a wide one.
static void window_sizes(void)
{
    static const struct { int width, height; } sizes[] = {{1280,720}, {640,360}, {1024,768}, {2560,1080}};
    Glow usual = {0};
    for (int i = 0; i < 4; ++i) {
        if (!resize(sizes[i].width,sizes[i].height)) {
            fprintf(stderr,"This desktop allows no window of %dx%d: skipped\n",sizes[i].width,sizes[i].height);
            continue;
        }
        stage();
        haunt(HAUNT_CASPER,16,16,false,0);
        game.sky_ticks = NIGHT;
        for (int edge = 0; edge < 2; ++edge) {
            look(16,16,ZOOM_HOME);
            if (edge) game.camera.center.x += haunt_reach(&game,&cast[0]).x-view_bounds().x-2;
            const Glow g = glow((Piece){GHOST,0});
            if (!i && !edge) usual = g;
            CHECK(fabs(g.size/usual.size-1) < .03 && fabs(g.inside/usual.inside-1) < .04);
            CHECK(fabs(g.rim/usual.rim-1) < .3);
        }
        rlCheckErrors();
        CHECK(!complaints);
    }
    CHECK(resize(VIEW_W,VIEW_H));
}

/* ---- pictures ------------------------------------------------------------------ */

static void line_up(const int *kinds, int n, int x, int y, int facing, const int *gaps)
{
    for (int i = 0; i < n; ++i) {
        const Footprint f = oriented(footprints[kinds[i]],facing);
        place(kinds[i],x+gaps[i]-f.w/2,y-gaps[i]-f.h/2,facing);
    }
}

// The fronts, and the same buildings from behind below them.
static void backs(void)
{
    static const int kinds[] = {RIB_EYE,HAUNTED_HOUSE,SPOOKY_HOUSE,HAUNTED_FISH_HOUSE,HAUNTED_OUTHOUSE};
    static const int gaps[] = {-6,-3,0,3,5};
    stage();
    line_up(kinds,5,13,13,0,gaps);
    line_up(kinds,5,20,20,2,gaps);
    look(16,15.2f,ZOOM_HOME+1);
}

// A street two lanes wide. The houses open onto it, the graveyard lies across.
static void haunted_street(void)
{
    static const struct { int kind, x, y, facing; } lots[] = {
        {HAUNTED_HOUSE,8,13,0}, {RIB_EYE,14,14,1}, {SPOOKY_HOUSE,19,14,1}, {HAUNTED_FISH_HOUSE,23,14,1},
        {HAUNTED_OUTHOUSE,27,15,1}, {SKULL_ROCK,8,19,0}, {PUMPKIN_PATCH,20,18,1}, {WITCH_CAULDRON,18,18,0},
        {GRAVESTONE_1,12,19,1}, {GRAVESTONE_2,14,19,1}, {GRAVESTONE_3,16,19,1}, {GRAVESTONE_2,12,21,1},
        {GRAVESTONE_3,14,21,1}, {GRAVESTONE_1,16,21,1}, {BLACK_PUMPKIN,18,20,0}, {SKULL_POLE,12,18,0},
        {SKULL_POLE,18,22,1}, {GAS_LAMP,12,15,0}, {GAS_LAMP,22,15,1}, {GAS_LAMP,29,18,0},
        {JACK_LANTERN,17,15,1}, {JACK_LANTERN,29,15,0}
    };
    stage();
    for (int x = 0; x < TOWN_SIZE; ++x) game.town.paths[16][x] = game.town.paths[17][x] = true;
    for (size_t i = 0; i < sizeof lots/sizeof *lots; ++i) place(lots[i].kind,lots[i].x,lots[i].y,lots[i].facing);
}

static void busy(void)
{
    haunted_street();
    haunt(HAUNT_RUSTY,14.6f,16,false,0);
    haunt(HAUNT_GARGOYLE,8.5f,17,false,1);
    haunt(HAUNT_CASPER,12,16.4f,false,1);
    haunt(HAUNT_GOOBER,18.6f,17.2f,true,0);
    haunt(HAUNT_GODZILLA,22,16.8f,false,1);
    haunt(HAUNT_CYCLOPS,26.4f,17,false,1);
    visitor(SPONGEBOB,16.6f,17,true);
    visitor(PATRICK,32.4f,17,true);
    set_clock(1234);
}

// Idle above, drifting along below, on bare sand.
static void draw_sand(void)
{
    draw_landscape(&game,&art);
    draw_town(&game,&art);
}

static Image cast_sheet(void)
{
    static const float spots[HAUNT_KINDS] = {-4.11f,-2.58f,-1.23f,.45f,2.48f,4.11f};
    Image all = GenImageColor(VIEW_W,VIEW_H,BLACK);
    for (int row = 0; row < 2; ++row) {
        stage();
        for (int i = 0; i < HAUNT_KINDS; ++i) haunt(i,16+spots[i],16-spots[i],false,row);
        set_clock(1234);
        look(16,16,ZOOM_MAX);
        game.camera.center.y -= 48;
        Image part = shot_on(draw_sand,BLACK);
        ImageDrawImageRec(&all,part,(Rectangle){0,VIEW_H/4,VIEW_W,VIEW_H/2},(Vector2){0,row*VIEW_H/2},WHITE);
        UnloadImage(part);
    }
    return all;
}

static const StoryLine *sample;
static void speech(void)
{
    Ui ui = {.game=&game,.art=&art,.draw=true};
    ui_panel(&ui,(Rectangle){64,490,1152,212});
    dialogue_speech(&ui,sample);
}

static void draw_speaker(void)
{
    draw_world();
    speech();
}

static void scripted_portrait(UiImage slot, const StoryLine *script, const StoryLine *ordinary, int outfit)
{
    const int who = script->who;
    Texture2D saved = art.ui[slot];
    CHECK(saved.id && saved.width == 128 && saved.height == 256 && saved.id != art.people[who].id);
    CHECK(ordinary->who == who && ordinary->face == script->face && ordinary->portrait == PORTRAIT_DEFAULT);
    stage();
    sample = script;
    Image scripted = shot_on(speech,BLACK);
    CHECK(outfit_earn(&game.day,outfit) && outfit_wear(&game.day,who,outfit));
    Image dressed = shot_on(speech,BLACK);
    CHECK(!compare(scripted,dressed,0).most && outfit_worn(&game.day,who) == outfit);
    UnloadImage(dressed);
    // The same scripted image can accompany a different expression.
    StoryLine curious = *script;
    curious.face = FACE_CURIOUS;
    sample = &curious;
    Image alternate = shot_on(speech,BLACK);
    CHECK(!compare(scripted,alternate,0).most);
    UnloadImage(alternate);
    // Replacing only the scripted texture must leave ordinary speech alone.
    sample = ordinary;
    Image normal = shot_on(speech,BLACK);
    art.ui[slot] = art.people[who];
    Image again = shot_on(speech,BLACK);
    CHECK(!compare(normal,again,0).most);
    sample = script;
    Image plain = shot_on(speech,BLACK);
    CHECK(compare(scripted,plain,20).over > 5000);
    art.ui[slot] = saved;
    UnloadImage(plain);
    UnloadImage(again);
    UnloadImage(normal);
    UnloadImage(scripted);
}

static void guest_street(const char *folder)
{
    scripted_portrait(UI_SACRED_TEXT,halloween_line(2008,1),halloween_line(2026,1),OUTFIT_SKELETON);
    scripted_portrait(UI_KRABS_MONEYGRUBBING,halloween_line(2000,4),story_line(TALK_PEARL,1),OUTFIT_NAVY);
    CHECK(art.ui[UI_FORTUNE_TELLER].width == 169 && art.ui[UI_FORTUNE_TELLER].height == 193);
    CHECK(art.ui[UI_KAREN].id != art.ui[UI_FORTUNE_TELLER].id);
    CHECK(art.cast->haunt_sheet.texture.width == 1584 && art.cast->haunt_sheet.texture.height == 1296);
    for (int did = 2000; did <= 2063; ++did) {
        for (int i = 0; (sample = halloween_line(did,i)); ++i) {
            for (const char *p = sample->text; *p;) {
                int bytes, code = GetCodepointNext(p,&bytes);
                int index = GetGlyphIndex(art.body,code);
                CHECK(index >= 0 && art.body.glyphs[index].value == code);
                p += bytes;
            }
        }
    }
    stage();
    look(16,16,ZOOM_MAX);
    Haunt *lamp = haunt(H_ANGLER_GUEST,16,16,false,0);
    set_clock(0);
    pose_haunts(&game,&art);
    Vector2 origin = haunt_foot(&game,lamp);
    CHECK(fabsf(art.cast->angler_lamp.x-28.31f) < .02f && fabsf(art.cast->angler_lamp.y+73.43f) < .02f);
    Vector2 idle = angler_lamp(&game,&art,lamp);
    lamp->moving = 1;
    set_clock(14);
    pose_haunts(&game,&art);
    Vector2 right = angler_lamp(&game,&art,lamp);
    CHECK(hypotf(right.x-idle.x,right.y-idle.y) > 1);
    lamp->left = true;
    Vector2 left = angler_lamp(&game,&art,lamp);
    CHECK(fabsf(left.x+right.x-2*origin.x) < .01f && left.y == right.y);
    game.sky_ticks = NIGHT;
    Image shine = shot();
    // Keep the posed body in place; displace the light alone for comparison.
    art.cast->angler_lamp.x += 64;
    BeginDrawing();
    ClearBackground(BLACK);
    draw_world();
    Image dark = LoadImageFromScreen();
    EndDrawing();
    CHECK(apart(GetImageColor(shine,left.x,left.y),GetImageColor(dark,left.x,left.y)) > 20);
    UnloadImage(dark);
    UnloadImage(shine);
    for (int i = 0; i < 4; ++i) {
        stage();
        look(16,16,ZOOM_MAX);
        game.camera.center.y -= 48;
        game.sky_ticks = i & 1 ? NIGHT : MIDDAY;
        set_clock(5);
        served = i < 2 ? art.food[BURGER] : art.food[KELP_SHAKE];
        for (int k = H_JENKINS_GUEST; k < H_GUESTS; ++k) {
            float d = (k-H_ANGLER_GUEST)*2.1f;
            Haunt *h = haunt(k,16+d,16-d,i&1,0);
            h->meal = i < 2 ? HAUNT_EATS : HAUNT_DRINKS;
            h->ticks = 5;
        }
        Image scene = shot();
        for (int j = 0; j < total; ++j) {
            static const Vector2 at[2][3] = {{{9.87f,-52.87f},{8.83f,-56.31f},{21.33f,-61.91f}},
                                              {{20.16f,-54.07f},{20.54f,-48.97f},{36.2f,-63.67f}}};
            Vector2 lip = art.cast->haunt_mouth[cast[j].kind], wanted = at[i/2][j];
            CHECK(hypotf(lip.x-wanted.x,lip.y-wanted.y) < .03f);
            CHECK(haunt_dish_box(&game,&art,j).width > 0);
        }
        if (folder) keep(scene,folder,TextFormat("guests-%d",i));
        else UnloadImage(scene);
    }
    served = (Texture2D){0};
    busy();
    haunt(H_JENKINS_GUEST,16,14,false,0);
    haunt(H_ANGLER_GUEST,20,16,true,1);
    haunt(H_SLASHER_GUEST,10,16,false,0);
    look(17,17,ZOOM_HOME);
    game.sky_ticks = NIGHT;
    CHECK(total == H_GUESTS);
    static const int lines[][2] = {{2006,0},{2050,0},{2010,1},{2010,3},{2010,5},{2046,0},{2054,0},{2046,3}};
    for (int i = 0; i < 8; ++i) {
        sample = halloween_line(lines[i][0],lines[i][1]);
        CHECK(sample);
        Image scene = shot_on(draw_speaker,BLACK);
        if (folder) keep(scene,folder,TextFormat("speaker-%d",i));
        else UnloadImage(scene);
    }
}

static void pictures(const char *folder)
{
    guest_street(folder);
    busy();
    look(17.2f,17.2f,ZOOM_HOME);
    keep(shot(),folder,"2-halloween-day");
    game.sky_ticks = NIGHT;
    keep(shot(),folder,"1-halloween-night");
    keep(cast_sheet(),folder,"3-cast");
    backs();
    keep(shot(),folder,"4-backs");
    // Both facings of the four requests from conditions 2022, 2052 and 2056.
    static const int wishes[] = {SCARY_TREE_1,SCARY_TREE_2,OLD_BOATMOBILE,SUNKEN_SHIP};
    static const int gaps[] = {-4,-2,1,4};
    stage();
    line_up(wishes,4,14,14,0,gaps);
    line_up(wishes,4,18,18,1,gaps);
    for (int i = 0; i < 3; ++i) {
        const int zoom[] = {ZOOM_MIN,ZOOM_HOME,ZOOM_MAX};
        look(16,15.6f,zoom[i]);
        for (int night = 0; night < 2; ++night) {
            game.sky_ticks = night ? NIGHT : MIDDAY;
            keep(shot(),folder,TextFormat("wishes-%d-%s",i,night ? "night" : "day"));
        }
    }
}

static float eased(float from, float to, float t)
{
    t = fminf(1,fmaxf(0,(t-from)/(to-from)));
    return t*t*(3-2*t);
}

// The ghosts drift down the street at the speeds of Units.csv. Rusty watches from
// his door until the Cyclops stops to argue.
static void clip(const char *folder)
{
    static const struct { HauntKind kind; float start, lane, seconds; } parade[] = {
        {HAUNT_GODZILLA,11.5f,17.1f,.71f}, {HAUNT_GARGOYLE,6.5f,16.9f,.62f}, {HAUNT_CYCLOPS,1.5f,17,.55f},
        {HAUNT_GOOBER,-5.5f,17.2f,.55f}, {HAUNT_CASPER,-12,16.9f,.5f}
    };
    enum { STOP = 252, GO = 318 };
    haunted_street();
    game.sky_ticks = NIGHT;
    look(16.4f,15.9f,ZOOM_HOME+2);
    for (int i = 0; i < 12*SIM_HZ; ++i) {
        const float still = eased(STOP-6,STOP+6,i)-eased(GO-6,GO+6,i);
        const float anger = eased(STOP+3,STOP+15,i)-eased(GO-9,GO+3,i);
        set_clock(i);
        total = 0;
        haunt(HAUNT_RUSTY,14.6f,16,i < STOP-36,0)->anger = anger;
        for (int j = 0; j < 5; ++j) {
            const bool cyclops = parade[j].kind == HAUNT_CYCLOPS;
            const float along = !cyclops || i < STOP ? i : i < GO ? STOP : i-(GO-STOP);
            Haunt *h = haunt(parade[j].kind,parade[j].start+along/(SIM_HZ*parade[j].seconds),
                             parade[j].lane+.16f*sinf(.063f*along+2*j),false,1);
            if (!cyclops) continue;
            h->moving = 1-still;
            h->anger = anger;
            h->left = i >= STOP && i < GO;
        }
        char name[16];
        snprintf(name,sizeof name,"%04d",i);
        keep(shot(),folder,name);
    }
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    const char *mode = argc > 1 ? argv[1] : "";
    const bool review = argc == 3 && !strcmp(mode,"--pictures");
    const bool numbers = argc == 2 && !strcmp(mode,"--measure"), film = argc == 3 && !strcmp(mode,"--clip");
    CHECK(argc == 1 || numbers || review || film);
    static Cast models;
    for (int i = 0; i < H_GUESTS; ++i)
        CHECK(rig_load(&models.haunts[i],TextFormat("assets/desktop/rigs/%s.rig",haunts[i].name)));
    if (numbers) measure(&models);
    if (numbers || argc == 1) guest_meals(&models);
    if (argc == 1) {
        clips(&models);
        meals(&models);
    }
    for (int i = 0; i < H_GUESTS; ++i) rig_free(&models.haunts[i]);
    if (numbers) return EXIT_SUCCESS;
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Haunts");
    if (!IsWindowReady()) {
        fprintf(stderr,"No display: skipped the checks that look at pictures\n");
        return 77;
    }
    view = viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    if (review) pictures(argv[2]);
    else if (film) clip(argv[2]);
    else {
        SetTraceLogCallback(listen);
        guest_street(NULL);
        in_order();
        in_the_city();
        passing();
        after_dark();
        drifting();
        fading();
        turned();
        Image plain = GenImageColor(48,48,MAGENTA);
        served = LoadTextureFromImage(plain);
        UnloadImage(plain);
        servings();
        in_front_of_light();
        UnloadTexture(served);
        served = (Texture2D){0};
        pointed_at();
        loops();
        clocked();
        brews();
        clicked();
        doors();
        chevrons();
        window_sizes();
    }
    city_free(city);
    art_unload(&art);
    CloseWindow();
    return EXIT_SUCCESS;
}
