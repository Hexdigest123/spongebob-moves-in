/* The Glove World rides on the boardwalk (HEX-301).
 *
 *   rides_render_test                      silent checks in a hidden window
 *   rides_render_test --measure            boxes and seats over a whole loop
 *   rides_render_test --time WIDTH HEIGHT  what each ride adds to a frame
 *   rides_render_test --pictures FOLDER    review images
 *   rides_render_test --clip FOLDER KIND   frames for a film, 30 a second
 *   rides_render_test --trip FOLDER        the same for somebody on the wheel
 *
 * No audio device and no save files. Without a display only the checks that need
 * no window run, and CTest reports the test as skipped. */
#include "editor.h"
#include "core/boardwalk.h"
#include "core/city_internal.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "render/homes.h"
#include "render/lighting.h"
#include "render/outfit_art.h"
#include "render/rides.c"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// The City's own rides, set up without buying them.
#define placed game.city->rides
#define total game.city->ride_count

/* ---- a pier to stand them on ----------------------------------------------- */

enum { MIDDAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

static Game game;
static Art art;

// a runs south along the shore and d away from it.
static Cell deck(int a, int d) { return (Cell){city_boardwalk(game.city).column*DAY_EDGE+d,STRIP_TOP+a}; }

static int free_lot(const FirstDay *day, int kind)
{
    for (int i = 0; i < LOT_COUNT; ++i)
        if (lot_kinds[i] == kind && !day_placed(day,i)) return i;
    return -1;
}

static void decorate(int kind, Cell c)
{
    CHECK(game.town.count < MAX_OBJECTS && town_at(&game.town,footprints,c) < 0 && !city_at(game.city,c));
    game.town.flipped[game.town.count] = false;
    game.town.objects[game.town.count++] = (Object){kind,c.x,c.y};
}

static void buy(int x, int y)
{
    CityQuote q;
    CHECK(city_quote(game.city,(Cell){x,y},&q) && city_purchase(game.city,q));
}

// The Sandbox starter streets as a fully bought Story town, with the main
// streets carried on to the shore and the four middle sections of the pier.
static void stage(void)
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

static void stage_ride(RideKind kind, int a, int d, int facing)
{
    Ride r = {.id=game.city->next_id++,.kind=kind,.at=deck(a,d),.facing=facing};
    CHECK(city_dynamic_site(game.city,&game.town,r.at,ride_lot(kind,facing),0,false) == PLACE_OK);
    placed[total++] = r;
}

static void stage_home(int a, int d, int facing)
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

static void visitor(int who, float a, float d)
{
    Cell c = deck((int)a,(int)d);
    game.neighbors[who] = game.walkers[who].cell = c;
    game.walkers[who].position = (Vector2){c.x+d-(int)d,c.y+a-(int)a};
}

static void set_clock(double ticks)
{
    game.clock.ticks = (unsigned long long)ticks;
    game.clock.remainder = ticks-(double)game.clock.ticks;
}

// Too big for a glove. Anyone else has to fit, also whoever joins the cast later.
static bool too_big(int who) { return who == LARRY || who == NEPTUNE || who == PEARL || who == MAN_RAY; }

// Somebody whose ride began at one tick, at another tick.
static void ride_at(int who, int from, double now)
{
    const int left = RIDE_TICKS-((int)floor(now)-from);
    const RidePhase phase = now < from ? RIDE_COMING : left > 0 ? RIDE_ABOARD : RIDE_PAYS;
    placed[0].phase = phase;
    placed[0].visitor = who;
    placed[0].ticks = phase == RIDE_ABOARD ? left : 0;
    set_clock(now);
}

/* ---- checks without a window ------------------------------------------------ */

typedef struct { float left, top, right, bottom; } Reach;

static Vector3 skinned(const RigVertex *v, const RigMatrix *pose, RideKind kind)
{
    float p[3] = {0};
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 4; ++k) p[i] += pose[v->joints[j]].m[i][k]*v->local[j][k];
    return (Vector3){rides[kind].scale*(p[0]-rides[kind].foot.x),rides[kind].scale*(rides[kind].foot.y-p[1]),p[2]};
}

// Everything a ride touches in one loop, in pixels at 100% zoom from the middle of its lot.
static Reach reach(const RigData *r, RideKind kind)
{
    Reach m = {INFINITY,INFINITY,-INFINITY,-INFINITY};
    for (int f = 0; f < 2*r->clips[0].count; ++f) {
        RigMatrix pose[48];
        rig_sample(r,0,.5f*f,pose);
        for (int i = 0; i < 3*r->triangles; ++i) {
            Vector3 p = skinned(&r->points[r->indices[i]],pose,kind);
            m = (Reach){fminf(m.left,p.x),fminf(m.top,p.y),fmaxf(m.right,p.x),fmaxf(m.bottom,p.y)};
        }
    }
    return m;
}

static void boxes(const Cast *cast)
{
    for (int k = 0; k < RIDE_KINDS; ++k) {
        const Rectangle b = rides[k].bare;
        const Reach m = reach(&cast->rides[k],k);
        const float spare[] = {m.left-b.x,m.top-b.y,b.x+b.width-m.right,b.y+b.height-m.bottom};
        for (int i = 0; i < 4; ++i) CHECK(spare[i] >= 0 && spare[i] < 1.5f);
        const Rectangle box = rides[k].box, both = GetCollisionRec(box,b); // Riders are up to riders().
        CHECK(!memcmp(&both,&b,sizeof b) && (k == FERRIS_WHEEL || !memcmp(&box,&b,sizeof b)));
        CHECK(fabsf(rides[k].contact*box.width-.4f*b.width) < .1f);
        // A glove may reach a little over the corner of the lot.
        const Footprint lot = ride_lot(k,0), turned = ride_lot(k,1);
        const float corner = 16*(lot.w+lot.h);
        CHECK(lot.w == turned.h && lot.h == turned.w);
        CHECK(-m.left <= corner+8 && m.right <= corner+8);
    }
}

// Riders never jump, and one glove takes over from the next near the ground.
static void wheel_seats(const Cast *cast)
{
    const int count = cast->rides[FERRIS_WHEEL].clips[0].count, n = ride_seats(FERRIS_WHEEL);
    CHECK(count == 120 && n == 6);
    int lowest = 0, changes = 0;
    for (int f = 0; f < count; ++f) {
        int now = 0;
        for (int i = 0; i < n; ++i) {
            Vector3 a = ride_seat(cast,FERRIS_WHEEL,i,f), b = ride_seat(cast,FERRIS_WHEEL,i,f+1);
            CHECK(hypotf(a.x-b.x,a.y-b.y) < 4 && fabsf(a.z-b.z) < .05f);
            if (a.y > ride_seat(cast,FERRIS_WHEEL,now,f).y) now = i;
        }
        if (now != lowest) CHECK(now == (lowest+1)%n && ++changes);
        lowest = now;
        Vector3 low = ride_seat(cast,FERRIS_WHEEL,now,f);
        CHECK(low.y > -36 && fabsf(low.x) < 36);
    }
    CHECK(changes == n);
}

// One more tick of a trip. The glove stays the same while anybody can be seen
// in it, and they come and go gradually.
static void tick(Game *g, Ride *ride, int turn)
{
    const int seat = trip.seat;
    const float shown = trip.shown;
    ++g->clock.ticks;
    ride->ticks -= g->fast ? 20 : 1;
    if (ride->ticks <= 0) return;
    follow(g,ride,turn);
    CHECK(fabsf(trip.shown-shown) <= 1.f/HOP+1e-5f && (trip.seat == seat || !trip.shown));
}

static bool at_bottom(const Cast *cast, double frame)
{
    const float y = ride_seat(cast,FERRIS_WHEEL,trip.seat,frame).y;
    for (int i = 0; i < ride_seats(FERRIS_WHEEL); ++i)
        if (ride_seat(cast,FERRIS_WHEEL,i,frame).y > y) return false;
    return ride_seat(cast,FERRIS_WHEEL,trip.seat,frame-1).y <= y+.2f &&
           ride_seat(cast,FERRIS_WHEEL,trip.seat,frame+1).y <= y+.2f;
}

// On at the bottom in the first glove that comes by, off at the bottom on its
// last time round, whenever they come and at either speed.
static void trips(const Cast *cast)
{
    const int turn = cast->rides[FERRIS_WHEEL].clips[0].count;
    for (int from = 0; from < turn; ++from)
        for (int fast = 0; fast < 2; ++fast) {
            Game g = {.clock.ticks=from,.fast=fast};
            Ride ride = {.id=1,.phase=RIDE_ABOARD,.ticks=RIDE_TICKS};
            trip.ride = 0;
            follow(&g,&ride,turn);
            CHECK(!trip.shown);
            int on = 0, off = 0, passed = 0;
            for (int t = 1; ride.ticks > 0; ++t) {
                const float shown = trip.shown;
                tick(&g,&ride,turn);
                if (ride.ticks <= 0) break;
                const bool boards = !on && trip.shown == 1, leaves = shown > 0 && !trip.shown;
                if (boards) on = t;
                if (leaves) off = t;
                CHECK(!(boards || leaves) || at_bottom(cast,from+t));
                for (int i = 0; !on && i < ride_seats(FERRIS_WHEEL); ++i)
                    passed += t >= HOP && (from+t)%turn == seats[FERRIS_WHEEL][i].low;
            }
            CHECK(!passed && on && on <= HOP+turn/5 && (off-on)%turn == 0);
            CHECK(!trip.shown && RIDE_TICKS/(fast ? 20 : 1)-off <= turn);
        }
}

// A new speed never moves anybody to another glove. Whoever got off early for
// the faster one gets on again, and nobody is left over at the end.
static void speeds(const Cast *cast)
{
    const int turn = cast->rides[FERRIS_WHEEL].clips[0].count;
    for (int first = 7; first < RIDE_TICKS; first += 311)
        for (int second = 1; second < 460; second += 29) {
            Game g = {0};
            Ride ride = {.id=1,.phase=RIDE_ABOARD,.ticks=RIDE_TICKS};
            trip.ride = 0;
            follow(&g,&ride,turn);
            int gone = 0;
            for (int t = 1; ride.ticks > 0; ++t) {
                g.fast = t > first && t <= first+second;
                tick(&g,&ride,turn);
                gone = trip.shown < 1 ? gone+1 : 0;
                CHECK(gone <= turn+2*HOP+turn/5 || ride.ticks < 2*turn);
            }
            CHECK(trip.shown <= 1.f/HOP+1e-5f);
        }
}

// The clock starts again at zero, whoever sat in the wheel before.
static void loaded(const Cast *cast)
{
    const int turn = cast->rides[FERRIS_WHEEL].clips[0].count;
    for (int left = RIDE_TICKS; left > 0; left -= left > 300 ? 97 : 1)
        for (int before = 0; before < 3; ++before) {
            Game g = {.clock.ticks=5000*before,.fast=before == 2};
            Ride ride = {.id=1,.phase=RIDE_ABOARD,.ticks=before == 1 ? 3000 : 1};
            trip.ride = 0;
            if (before) follow(&g,&ride,turn);
            g = (Game){0};
            ride.ticks = left;
            follow(&g,&ride,turn);
            for (int t = 1; t < 2*HOP+turn/5; ++t) tick(&g,&ride,turn);
            CHECK(left < 2*turn || (trip.shown == 1 && trip.seat < ride_seats(FERRIS_WHEEL)));
        }
}

static void sampled(const Cast *cast)
{
    Game g = {0};
    for (int k = 0; k < RIDE_KINDS; ++k) {
        const int count = cast->rides[k].clips[0].count;
        g.clock = (SimClock){.ticks=7,.remainder=.25};
        CHECK(ride_frame(&g,cast,k) == 7.25f);
        g.clock.ticks += 1000000ull*count; // Months into a town.
        CHECK(ride_frame(&g,cast,k) == 7.25f);
    }
}

/* ---- checks in a hidden window ------------------------------------------------ */

static void look(float a, float d, int zoom)
{
    Cell c = deck(0,0);
    game.camera = (TownCamera){project(c.x-.5f+d,c.y-.5f+a),zoom};
}

static void draw_world(void)
{
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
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

// One kind's sheet at a moment.
static Image sheet(RideKind kind, double ticks)
{
    set_clock(ticks);
    pose_rides(&game,&art);
    Image image = LoadImageFromTexture(art.cast->ride_sheet[kind].texture);
    CHECK(image.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return image;
}

// The step from the end of the clip to its start looks like any other, also
// between two ticks, and nothing touches the rim of the sheet.
static void loops(void)
{
    stage();
    for (int k = 0; k < RIDE_KINDS; ++k) {
        total = 0;
        stage_ride(k,20,2,0);
        const int steps = 2*art.cast->rides[k].clips[0].count;
        Image first = sheet(k,0), last = ImageCopy(first);
        long most = 0, wrap = 0;
        for (int i = 1; i <= steps; ++i) {
            Image next = sheet(k,.5*i);
            long n = compare(last,next,40).over;
            CHECK(n > 0);
            if (i <= steps-3) most = n > most ? n : most;
            else wrap = n > wrap ? n : wrap;
            const Color *p = next.data;
            const int w = next.width, h = next.height, rim = SS*(EDGE-1);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; x += y < rim || y >= h-rim || x != rim-1 ? 1 : w-2*rim+1)
                    CHECK(!p[y*w+x].a);
            UnloadImage(last);
            last = next;
        }
        CHECK(!compare(first,last,0).most && wrap <= most);
        UnloadImage(first);
        UnloadImage(last);
    }
}

// What the car adds to the sheet. Without it, all its corners are in one place.
static long car_pixels(double ticks)
{
    RigData *r = &art.cast->rides[ROLLERCOASTER];
    const int n = 3*r->triangles, car = rig_joint(r,"BN_CAR");
    static uint16_t kept[3*4096];
    memcpy(kept,r->indices,n*sizeof *kept);
    Image with = sheet(ROLLERCOASTER,ticks);
    for (int i = 0; i < n; ++i)
        if (r->points[kept[i]].joints[0] == car) r->indices[i] = kept[i-i%3];
    Image without = sheet(ROLLERCOASTER,ticks);
    memcpy(r->indices,kept,n*sizeof *kept);
    long count = compare(with,without,0).over;
    UnloadImage(with);
    UnloadImage(without);
    return count;
}

static float car_leap(int frame)
{
    const RigData *r = &art.cast->rides[ROLLERCOASTER];
    const int car = rig_joint(r,"BN_CAR"), count = r->clips[0].count;
    const RigMatrix *a = r->clips[0].frames+frame*r->bones+car, *b = r->clips[0].frames+(frame+1)%count*r->bones+car;
    return hypotf(hypotf(a->m[0][3]-b->m[0][3],a->m[1][3]-b->m[1][3]),a->m[2][3]-b->m[2][3]);
}

// The car returns to the start out of sight, also between two frames. On the way
// round it only ever vanishes for a moment.
static void lap(void)
{
    stage();
    stage_ride(ROLLERCOASTER,20,2,0);
    look(22,4,ZOOM_HOME);
    for (int f = 525; f <= 620; ++f) {
        const int looks = car_leap(f%600) > .3f ? 16 : 1;
        for (int i = 0; i < looks; ++i) CHECK(!car_pixels(f%600+i/(double)looks));
    }
    for (int f = 24, gone = 0; f < 522; f += 3) {
        gone = car_pixels(f) ? 0 : gone+3;
        CHECK(gone < SIM_HZ/2);
    }
}

/* ---- somebody on the wheel ------------------------------------------------ */

static const Ride *subject;

enum { NO_PARTS, FRONT_PARTS, ALL_PARTS };

// Leave out some of the wheel. In front are the ring, and the legs with the
// cap of the hub.
static void only_parts(int parts)
{
    static uint16_t kept[3*4096];
    RigData *r = &art.cast->rides[FERRIS_WHEEL];
    if (!kept[1]) memcpy(kept,r->indices,3*r->triangles*sizeof *kept);
    RigMatrix pose[48];
    rig_sample(r,0,0,pose);
    for (int i = 0; i < 3*r->triangles; ++i) {
        const RigVertex *v = &r->points[kept[i-i%3]];
        const bool front = !strcmp(r->names[v->joints[0]],"BN_ROOT") && skinned(v,pose,FERRIS_WHEEL).z > .5f;
        r->indices[i] = parts == ALL_PARTS || (front && parts == FRONT_PARTS) ? kept[i] : kept[i-i%3];
    }
}

static Image wheel_with(int parts, bool rider)
{
    const RidePhase phase = placed[0].phase;
    if (!rider) placed[0].phase = RIDE_OPEN;
    only_parts(parts);
    pose_actors(&game,&art);
    only_parts(ALL_PARTS);
    placed[0].phase = phase;
    Image image = LoadImageFromTexture(art.cast->ride_sheet[FERRIS_WHEEL].texture);
    ImageFlipVertical(&image);
    return image;
}

static void stage_wheel(int facing)
{
    stage();
    stage_ride(FERRIS_WHEEL,24,4,facing);
    subject = &placed[0];
    look(22.4f,2,ZOOM_HOME);
    trip.ride = 0;
}

static Reach drawn(Image image)
{
    Reach m = {INFINITY,INFINITY,-INFINITY,-INFINITY};
    const Color *p = image.data;
    for (int i = 0; i < image.width*image.height; ++i) {
        const int x = i%image.width, y = i/image.width;
        if (p[i].a) m = (Reach){fminf(m.left,x),fminf(m.top,y),fmaxf(m.right,x+1),fmaxf(m.bottom,y+1)};
    }
    return m;
}

// Where the body ends below a point. Arms may hang lower.
static int body_end(Image image, float x)
{
    const Color *p = image.data;
    for (int i = image.width*image.height-1; i >= 0; --i)
        if (p[i].a > 200 && fabsf(i%image.width-x) < 3*SS) return i/image.width+1;
    return 0;
}

// Only the front of the wheel ever covers a rider, never a glove or a spoke.
// Returns the visible share.
static double uncovered(Image alone, Image whole, Image front)
{
    const Color *a = alone.data, *w = whole.data, *f = front.data;
    long size = 0, seen = 0;
    for (int i = 0; i < alone.width*alone.height; ++i) {
        if (a[i].a != 255) continue;
        // The tips of fur round differently on another background.
        const bool rider = apart(a[i],w[i]) < 3, covered = f[i].a && !apart(f[i],w[i]);
        CHECK(rider || covered);
        seen += rider;
        ++size;
    }
    CHECK(size > 1000);
    return seen/(double)size;
}

// Everyone who fits, over a whole turn and with every face, also in fur: all
// of them is there, and they sit on the cuff of their glove.
static void riders(void)
{
    const Rectangle box = rides[FERRIS_WHEEL].box;
    for (int i = 0; i < 2*RESIDENT_COUNT; ++i) {
        const int who = i/2;
        if (too_big(who)) continue;
        stage_wheel(0);
        game.moods[who].face = i%FACE_COUNT;
        game.day.fur_ticks[who] = i%2 ? 1000 : 0;
        double most = 0, least = 1;
        for (int f = 0; f < 120; f += 3) {
            ride_at(who,1000+7*i,1000+7*i+40+f);
            Image front = wheel_with(FRONT_PARTS,false), alone = wheel_with(NO_PARTS,true),
                  whole = wheel_with(ALL_PARTS,true);
            CHECK(trip.shown == 1);
            const Reach m = drawn(alone);
            const Vector3 seat = ride_seat(art.cast,FERRIS_WHEEL,trip.seat,ride_frame(&game,art.cast,FERRIS_WHEEL));
            const float x = SS*(EDGE-box.x+seat.x), y = SS*(EDGE-box.y+seat.y);
            CHECK(m.left > SS && m.top > SS && m.right < alone.width-SS && m.bottom < alone.height-SS);
            CHECK(m.left < x-6*SS && m.right > x+6*SS && m.top < y-18*SS && m.bottom < y+16*SS);
            CHECK(body_end(alone,x) > y-SS);
            const double share = uncovered(alone,whole,front);
            most = fmax(most,share);
            least = fmin(least,share);
            UnloadImage(alone);
            UnloadImage(whole);
            UnloadImage(front);
        }
        CHECK(most > .95 && least < .8); // Now in the open, now behind the ring.
    }
}

// A rider changes one cell of the cast's sheet and stays clear of its border.
static void own_cell(void)
{
    enum { SIDE = 432 };
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (too_big(who)) continue;
        stage_wheel(0);
        game.day.fur_ticks[who] = 1000;
        ride_at(who,1000,1050);
        Image shots[2];
        for (int i = 0; i < 2; ++i) {
            placed[0].phase = i ? RIDE_ABOARD : RIDE_OPEN;
            pose_actors(&game,&art);
            shots[i] = LoadImageFromTexture(art.cast->sheet.texture);
        }
        Color *a = shots[0].data;
        const Color *b = shots[1].data;
        for (int i = 0; i < shots[0].width*shots[0].height; ++i) a[i].a = memcmp(a+i,b+i,sizeof *a) ? 255 : 0;
        const Reach m = drawn(shots[0]);
        CHECK((int)m.left/SIDE == (int)m.right/SIDE && (int)m.top/SIDE == (int)m.bottom/SIDE);
        // Readback is upside down. Pearl's other pose follows Gary, then the rider.
        CHECK((shots[0].height/SIDE-1-(int)m.top/SIDE)*ACTOR_COLUMNS+(int)m.left/SIDE == GARY_SLOT+2);
        CHECK((int)m.left%SIDE > 6*SS && (int)m.right%SIDE < SIDE-6*SS && (int)m.top%SIDE > 6*SS && (int)m.bottom%SIDE < SIDE-6*SS);
        UnloadImage(shots[0]);
        UnloadImage(shots[1]);
    }
}

// Change while seated, keeping the clock fixed. Compare the actual rider with
// the same attachments but the old skin, then check every hat at the top.
static void dressed_riders(void)
{
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        int who = outfit_defs[i].who;
        stage_wheel(i%2);
        CHECK(day_present(&game.day,who) && outfit_earn(&game.day,i));
        ride_at(who,1190,1256);
        game.day.riders = game.day.aboard = resident_bit(who);
        Image usual = wheel_with(NO_PARTS,true);
        CHECK(outfit_wear(&game.day,who,i));
        Image worn = wheel_with(NO_PARTS,true);
        Dress dress = resident_dress(&art,&game,who);
        CHECK(dress.outfit == i && trip.shown == 1);
        art.cast->outfits.skin[i] = art.cast->skin[who];
        Image old_skin = wheel_with(NO_PARTS,true);
        art.cast->outfits.skin[i] = dress.skin;
        CHECK(compare(worn,old_skin,10).over > 100);
        if (dress.vertices) CHECK(compare(old_skin,usual,10).over > 100);
        Reach m = drawn(worn);
        CHECK(m.top > SS && m.left > SS && m.right < worn.width-SS && m.bottom < worn.height-SS);
        if (i == OUTFIT_TREE) {
            const Vector2 ground = ride_ground(&game,subject);
            const Rectangle b = rides[FERRIS_WHEEL].box;
            const Vector3 seat = ride_seat(art.cast,FERRIS_WHEEL,trip.seat,ride_frame(&game,art.cast,FERRIS_WHEEL));
            const Vector2 star = {ground.x+seat.x,ground.y+m.top/SS+b.y-EDGE+5};
            CHECK(star.y < ground.y+seat.y-72 && ride_hit(&game,&art,subject,star));
        }
        CHECK(outfit_wear(&game.day,who,-1));
        Image restored = wheel_with(NO_PARTS,true);
        CHECK(!compare(usual,restored,0).most);
        UnloadImage(usual);
        UnloadImage(worn);
        UnloadImage(old_skin);
        UnloadImage(restored);
    }
}

// How much a rider changes the picture of the wheel.
static double presence(void)
{
    Image without = wheel_with(ALL_PARTS,false), with = wheel_with(ALL_PARTS,true);
    const Color *a = with.data, *b = without.data;
    double sum = 0;
    for (int i = 0; i < with.width*with.height; ++i) sum += apart(a[i],b[i]);
    UnloadImage(with);
    UnloadImage(without);
    return sum;
}

// They fade in at the first glove that comes by, and out on their last time round.
// Nobody is seen before or after that, on the way there or once the pay waits.
static void comes_and_goes(void)
{
    enum { FROM = 1003 };
    stage_wheel(0);
    ride_at(PATRICK,FROM,FROM+60);
    const double whole = presence();
    int partly = 0;
    CHECK(whole > 1e6);
    for (int t = -4; t < RIDE_TICKS+4; t += t == 40 ? RIDE_TICKS-180 : 2) {
        ride_at(PATRICK,FROM,FROM+t);
        const double share = presence()/whole, shown = trip.shown;
        CHECK(share >= .35*shown && share <= 1.05*shown);
        partly += shown > 0 && shown < 1;
    }
    CHECK(partly == 8);
}

// The coaster hides its visitor. They don't turn up in the wheel beside it, and
// whoever sits there looks the same with and without them.
static void side_by_side(void)
{
    stage();
    stage_ride(FERRIS_WHEEL,28,4,0);
    stage_ride(ROLLERCOASTER,19,2,0);
    look(24,4,ZOOM_HOME);
    for (int taken = 0; taken < 2; ++taken) {
        ride_at(SANDY,1003,1015); // Just fading in.
        if (!taken) placed[0].phase = RIDE_OPEN;
        placed[1].visitor = PATRICK;
        placed[1].ticks = placed[0].ticks;
        Image shots[3][RIDE_KINDS];
        for (int i = 0; i < 3; ++i) { // The wheel alone, with the coaster, and with somebody on that as well.
            total = i ? 2 : 1;
            placed[1].phase = i == 2 ? RIDE_ABOARD : RIDE_OPEN;
            pose_actors(&game,&art);
            for (int k = 0; k < RIDE_KINDS; ++k) shots[i][k] = LoadImageFromTexture(art.cast->ride_sheet[k].texture);
        }
        CHECK(!compare(shots[0][FERRIS_WHEEL],shots[1][FERRIS_WHEEL],0).most);
        CHECK(!compare(shots[1][FERRIS_WHEEL],shots[2][FERRIS_WHEEL],0).most);
        CHECK(!compare(shots[1][ROLLERCOASTER],shots[2][ROLLERCOASTER],0).most);
        for (int i = 0; i < 3*RIDE_KINDS; ++i) UnloadImage(shots[i/RIDE_KINDS][i%RIDE_KINDS]);
    }
}

// The ways a ride can look: in each facing, and the wheel also with a rider.
static int ride_looks(RideKind kind) { return ride_facings(kind)*(kind == FERRIS_WHEEL ? 2 : 1); }

static void stage_look(RideKind kind, int index)
{
    const int facings = ride_facings(kind);
    total = 0;
    stage_ride(kind,20,2,index%facings);
    subject = &placed[0];
    set_clock(17);
    if (index >= facings) ride_at(SANDY,-1000,17);
}

// A click on the rider's face is a click on the wheel, wherever they are. An
// empty wheel ends at its gloves.
static void clicks(void)
{
    for (int facing = 0; facing < 2; ++facing)
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
            stage_wheel(facing);
            look(22.4f,2,zoom);
            const Vector2 ground = ride_ground(&game,subject);
            const float z = zoom_scale(zoom);
            int above = 0;
            for (int f = 0; f < 120; f += 5) {
                ride_at(SPONGEBOB,1000,1040+f);
                pose_actors(&game,&art);
                const Vector3 seat = ride_seat(art.cast,FERRIS_WHEEL,trip.seat,ride_frame(&game,art.cast,FERRIS_WHEEL));
                const Vector2 face = {ground.x+z*(facing ? -seat.x : seat.x),ground.y+z*(seat.y-30)};
                const Vector2 crown = {face.x,face.y-z*35}, sky = {face.x,face.y-z*60};
                CHECK(ride_hit(&game,&art,subject,face) && ride_hit(&game,&art,subject,crown));
                placed[0].phase = RIDE_OPEN;
                pose_actors(&game,&art);
                if (crown.y > ground.y-200*z) continue;
                CHECK(!ride_hit(&game,&art,subject,crown) && !ride_hit(&game,&art,subject,sky));
                ++above;
            }
            CHECK(above > 3 && !ride_hit(&game,&art,subject,(Vector2){ground.x,ground.y+40*z}));
        }
}

// The town's clock alone moves a ride.
static void clocked(void)
{
    stage();
    for (int k = 0; k < RIDE_KINDS; ++k) {
        total = 0;
        stage_ride(k,20,2,0);
        look(22,4,ZOOM_HOME);
        set_clock(31);
        Image first = shot();
        Texture2D texture = art.cast->ride_sheet[k].texture;
        Image pose = LoadImageFromTexture(texture);
        WaitTime(.05);
        for (int i = 0; i < 5; ++i) {
            CHECK(!sim_advance(&game.clock,.02,true));
            Image paused = shot(), still = LoadImageFromTexture(texture);
            CHECK(!compare(pose,still,0).most);
            CHECK(!compare(first,paused,0).most);
            UnloadImage(still);
            UnloadImage(paused);
        }
        CHECK(sim_advance(&game.clock,.1,false) == 3);
        Image later = shot();
        Image moving = LoadImageFromTexture(texture);
        CHECK(compare(pose,moving,40).over > 200);
        CHECK(compare(first,later,40).over > 200);
        set_clock(31);
        Image again = shot();
        Image restored = LoadImageFromTexture(texture);
        CHECK(!compare(pose,restored,0).most);
        CHECK(!compare(first,again,0).most);
        UnloadImage(restored);
        UnloadImage(moving);
        UnloadImage(pose);
        UnloadImage(first);
        UnloadImage(later);
        UnloadImage(again);
    }
}

static int figure = -1; // A resident, or the first house.

static void draw_subject(void) { draw_ride(&art,subject,ride_box(&game,subject),false,WHITE); }

static void draw_figure(void)
{
    if (figure >= 0) {
        draw_actor(&art,figure,resident_box(&game,figure),game.walkers[figure].left,WHITE);
        return;
    }
    Object o = home_object(city_home(game.city,0));
    Texture2D t = art.objects[o.kind];
    DrawTexturePro(t,(Rectangle){0,0,t.width,t.height},object_box(&game,&art,o,0),(Vector2){0},0,WHITE);
}

// What looks the same on black and on white is opaque.
enum { CLEAR, EDGES, OPAQUE };
static Image cover(void (*draw)(void))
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

static Difference inside(Image mask, Image p, Image q, long *size)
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

// Someone nearer than the middle of the lot covers the ride, someone farther
// away shows only through its gaps.
static void hidden_behind(void)
{
    for (int k = 0; k < RIDE_KINDS; ++k)
        for (int i = 0; i < ride_looks(k); ++i)
            for (int house = 0; house < 2; ++house)
                for (int front = 0; front < 2; ++front) {
                    stage();
                    stage_look(k,i);
                    const Footprint lot = ride_lot(k,subject->facing);
                    float a = front ? 20+lot.h : 19, d = front ? 1+lot.w : 2;
                    if (house) stage_home((int)a,(int)d,0);
                    figure = house ? -1 : SPONGEBOB;
                    look(21,4,ZOOM_HOME);
                    if (!house) visitor(SPONGEBOB,a,d);
                    CHECK(art_sync_civilians(&art,game.city,false));
                    Image both = shot();
                    Image mask = cover(front ? draw_figure : draw_subject);
                    // Take away the one behind.
                    if (front) total = 0;
                    else if (house) game.city->home_count = 0;
                    else game.walkers[SPONGEBOB].position.x -= 60;
                    Image alone = shot();
                    long size;
                    Difference d1 = inside(mask,both,alone,&size);
                    CHECK(size > 1500 && !d1.over);
                    CHECK(compare(both,alone,20).over > 300); // They do overlap.
                    if (house && !front) game.city->home_count = 1;
                    UnloadImage(both);
                    UnloadImage(alone);
                    UnloadImage(mask);
                }
}

// The shadow lies to the left in the morning and to the right in the evening.
static void shadowed(void)
{
    stage();
    for (int k = 0; k < RIDE_KINDS; ++k)
        for (int evening = 0; evening < 2; ++evening) {
            total = 0;
            stage_ride(k,20,2,0);
            subject = &placed[0];
            look(22,4,ZOOM_HOME);
            game.sky_ticks = evening ? DAYLIGHT_TICKS-60*SIM_HZ : 60*SIM_HZ;
            const Vector2 ground = ride_ground(&game,subject);
            Image mask = cover(draw_subject), with = shot();
            total = 0;
            Image without = shot();
            const Color *m = mask.data, *a = with.data, *b = without.data;
            double side = 0;
            long count = 0;
            for (int i = 0; i < mask.width*mask.height; ++i) {
                if (m[i].a != CLEAR || apart(a[i],b[i]) < 3) continue;
                CHECK(a[i].r <= b[i].r && a[i].g <= b[i].g+1); // The shade is blue.
                side += i%mask.width-ground.x;
                ++count;
            }
            CHECK(count > 5000 && (evening ? side > 20*count : side < -20*count));
            UnloadImage(mask);
            UnloadImage(with);
            UnloadImage(without);
        }
    game.sky_ticks = MIDDAY;
}

// No part of a ride or its rider glows, and the lit windows behind it stay
// behind it. Only their soft wash falls on it, as on any other building.
static void after_dark(void)
{
    for (int k = 0; k < RIDE_KINDS; ++k)
        for (int j = 0; j < ride_looks(k); ++j) {
            stage();
            stage_look(k,j);
            look(21,4,ZOOM_HOME);
            Image mask = cover(draw_subject), day = shot();
            game.sky_ticks = NIGHT;
            Image dark = shot();
            stage_home(19,2,0);
            CHECK(art_sync_civilians(&art,game.city,false));
            Image lit = shot();
            const Color *m = mask.data, *d = day.data, *n = dark.data, *l = lit.data;
            long windows = 0;
            for (int i = 0; i < mask.width*mask.height; ++i) {
                // The night is blue. A lamp of its own would show in red and green.
                if (m[i].a == OPAQUE)
                    CHECK(n[i].r < d[i].r/2+20 && n[i].g < d[i].g/2+32 && apart(n[i],l[i]) < 45);
                else windows += apart(n[i],l[i]) > 60;
            }
            CHECK(windows > 1000);
            UnloadImage(mask);
            UnloadImage(day);
            UnloadImage(dark);
            UnloadImage(lit);
        }
}

// The bulbs of an outing blink in daylight as well, but never through a ride.
static void outing_behind(void)
{
    for (int k = 0; k < RIDE_KINDS; ++k)
        for (int night = 0; night < 2; ++night) {
            stage();
            Object *cinema = game.town.objects;
            while (cinema->kind != CINEMA) ++cinema;
            const Cell c = deck(20,0);
            *cinema = (Object){CINEMA,c.x,c.y};
            stage_ride(k,20,4,0);
            subject = &placed[0];
            look(21,4,ZOOM_HOME);
            set_clock(17);
            game.sky_ticks = night ? NIGHT : MIDDAY;
            Image mask = cover(draw_subject), shots[2][2];
            for (int bare = 0; bare < 2; ++bare)
                for (int on = 0; on < 2; ++on) {
                    total = !bare;
                    game.day.outing = (Outing){.kind=MOVIE_NIGHT,.inside=on ? OUTING_PAIR : 0};
                    shots[bare][on] = shot();
                }
            long size;
            CHECK(!inside(mask,shots[0][0],shots[0][1],&size).over);
            CHECK(inside(mask,shots[1][0],shots[1][1],&size).over > 100);
            CHECK(compare(shots[0][0],shots[0][1],0).over > 40);
            for (int i = 0; i < 4; ++i) UnloadImage(shots[i/2][i%2]);
            UnloadImage(mask);
        }
}

static Rectangle card;
static void draw_card(void) { draw_ride(&art,subject,ride_fit(subject->kind,subject->facing,card),false,WHITE); }

// In a menu, a ride fills its card over the loop, and no head ever sticks out.
static void in_a_menu(void)
{
    static const Rectangle cards[] = {{500,200,196,286}, {400,200,300,260}};
    stage();
    for (int k = 0; k < RIDE_KINDS; ++k)
        for (int j = 0; j < 2*ride_looks(k); ++j) {
            stage_look(k,j/2);
            look(21,4,ZOOM_HOME);
            card = cards[j%2];
            Reach all = {INFINITY,INFINITY,-INFINITY,-INFINITY};
            for (int f = 0; f < 120; f += 6) {
                set_clock(17+f);
                Image mask = cover(draw_card);
                const Color *m = mask.data;
                for (int i = 0; i < mask.width*mask.height; ++i) {
                    if (m[i].a == CLEAR) continue;
                    const int x = i%mask.width, y = i/mask.width;
                    all = (Reach){fminf(all.left,x),fminf(all.top,y),fmaxf(all.right,x+1),fmaxf(all.bottom,y+1)};
                }
                UnloadImage(mask);
            }
            CHECK(all.left >= card.x-1 && all.right <= card.x+card.width+1);
            CHECK(all.top >= card.y-1 && all.bottom <= card.y+card.height+1);
            const float share = fmaxf((all.right-all.left)/card.width,(all.bottom-all.top)/card.height);
            CHECK(share > (j/2 < ride_facings(k) ? .95f : .75f)); // There is room for taller riders.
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

// How much of the window the ride fills, in pixels of the 1280x720 view.
static double filled(void)
{
    Rectangle b = ride_box(&game,subject);
    b = (Rectangle){view.x+view.scale*b.x-1,view.y+view.scale*b.y-1,view.scale*b.width+2,view.scale*b.height+2};
    Image mask = cover(draw_subject);
    const Color *m = mask.data;
    double count = 0;
    for (int i = 0; i < mask.width*mask.height; ++i) {
        if (m[i].a == CLEAR) continue;
        count += m[i].a == OPAQUE ? 1 : .5;
        CHECK(CheckCollisionPointRec((Vector2){i%mask.width+.5f,i/mask.width+.5f},b));
    }
    UnloadImage(mask);
    return count/(view.scale*view.scale);
}

// Every window shows the same ride and rider, also at the very edge of a wide one.
static void window_sizes(void)
{
    static const struct { int width, height; } sizes[] = {
        {1280,720}, {640,360}, {1024,768}, {2560,1080}, {3840,1080}
    };
    static double usual[RIDE_KINDS][4];
    stage();
    for (int i = 0; i < 5; ++i) {
        const int w = sizes[i].width, h = sizes[i].height;
        if (!resize(w,h)) {
            fprintf(stderr,"This desktop allows no window of %dx%d: skipped\n",w,h);
            continue;
        }
        for (int k = 0; k < RIDE_KINDS; ++k)
            for (int j = 0; j < ride_looks(k); ++j) {
                stage_look(k,j);
                look(21,2,ZOOM_HOME);
                double size = filled();
                if (!i) usual[k][j] = size;
                CHECK(fabs(size/usual[k][j]-1) < .02);
                CHECK(j < ride_facings(k) || size > usual[k][j-ride_facings(k)]+500);
                game.camera.center.x += ride_box(&game,subject).x-view_bounds().x-2;
                CHECK(fabs(filled()/size-1) < .02);
                for (int night = 0; night < 2; ++night) {
                    game.sky_ticks = night ? NIGHT : MIDDAY;
                    UnloadImage(shot());
                }
                game.sky_ticks = MIDDAY;
                rlCheckErrors();
                CHECK(!complaints);
            }
    }
    CHECK(resize(VIEW_W,VIEW_H));
}

/* ---- numbers, pictures and timings ---------------------------------------------- */

static void measure(const Cast *cast)
{
    for (int k = 0; k < RIDE_KINDS; ++k) {
        const Reach m = reach(&cast->rides[k],k);
        const Rectangle b = rides[k].box;
        const int count = cast->rides[k].clips[0].count, n = ride_seats(k);
        printf("%s: %d frames, touches x %.1f..%.1f y %.1f..%.1f, box {%g,%g,%g,%g}\n",rides[k].name,count,
               m.left,m.right,m.top,m.bottom,b.x,b.y,b.width,b.height);
        for (int f = 0; f < count; f += count/24) {
            printf("  %3d",f);
            for (int i = 0; i < n; ++i) {
                Vector3 s = ride_seat(cast,k,i,f);
                printf("  %6.1f %6.1f %5.2f",s.x,s.y,s.z);
            }
            printf("\n");
        }
        for (int f = 0, last = -1; f < count && n > 1; ++f) {
            int low = 0;
            for (int i = 1; i < n; ++i) if (ride_seat(cast,k,i,f).y > ride_seat(cast,k,low,f).y) low = i;
            if (low != last) printf("  seat %d is lowest from frame %d\n",low,f);
            last = low;
        }
    }
}

static void keep(Image image, const char *folder, const char *name)
{
    CHECK(ExportImage(image,TextFormat("%s/%s.png",folder,name)));
    UnloadImage(image);
}

// The middle of the pier with houses and visitors: the wheel by itself, or the
// coaster with the wheel beside it.
static void furnish(RideKind kind)
{
    static const struct { int a, d, facing; } houses[RIDE_KINDS][3] = {
        [FERRIS_WHEEL] = {{20,3,0}, {29,3,0}, {17,5,1}},
        [ROLLERCOASTER] = {{15,3,0}, {23,0,0}, {33,2,0}}
    };
    static const struct { int who; float a, d; } visitors[RIDE_KINDS][5] = {
        [FERRIS_WHEEL] = {{SPONGEBOB,25,7}, {PATRICK,27.5f,6}, {SQUIDWARD,23,6}, {PLANKTON,27,8}, {LARRY,25.2f,2}},
        [ROLLERCOASTER] = {{SPONGEBOB,24,7.5f}, {SQUIDWARD,25.4f,7}, {PATRICK,31.8f,6.4f}, {PLANKTON,20,8},
                           {LARRY,27.6f,3}}
    };
    const bool both = kind == ROLLERCOASTER;
    stage();
    if (both) stage_ride(ROLLERCOASTER,19,2,0);
    stage_ride(FERRIS_WHEEL,both ? 28 : 24,4,0);
    for (int i = 0; i < 3; ++i) stage_home(houses[kind][i].a,houses[kind][i].d,houses[kind][i].facing);
    for (int i = 0; i < 5; ++i) visitor(visitors[kind][i].who,visitors[kind][i].a,visitors[kind][i].d);
    CHECK(art_sync_civilians(&art,game.city,false));
    look(both ? 22.6f : 24,both ? 2.2f : 3,ZOOM_HOME+1);
}

// Six moments of one loop, side by side.
static Image moments(const int frames[6], float a, float d, int zoom)
{
    enum { COLS = 3, W = 424, H = 358 };
    Image all = GenImageColor(VIEW_W,VIEW_H,(Color){10,52,72,255});
    for (int i = 0; i < 6; ++i) {
        set_clock(frames[i]);
        look(a,d,zoom);
        Image image = shot();
        ImageDrawImageRec(&all,image,(Rectangle){(VIEW_W-W)/2,(VIEW_H-H)/2,W,H},
                          (Vector2){2+(W+2)*(i%COLS),1+(H+2)*(i/COLS)},WHITE);
        UnloadImage(image);
    }
    return all;
}

// Six riders side by side, each at another point of the turn.
static void group(const char *folder, const char *name, int zoom, bool night)
{
    enum { COLS = 3, W = 424, H = 358 };
    static const struct { int who, frame; } panels[6] = {
        {SPONGEBOB,42}, {PATRICK,55}, {SANDY,66}, {PLANKTON,37}, {SQUIDWARD,74}, {PUFF,50}
    };
    Image all = GenImageColor(VIEW_W,VIEW_H,(Color){10,52,72,255});
    for (int i = 0; i < 6; ++i) {
        stage_wheel(0);
        decorate(STREET_LIGHT,deck(21,5));
        if (night) game.sky_ticks = NIGHT;
        // Everyone boards seat 0, which is lowest at frame 1.
        ride_at(panels[i].who,1190,1201+panels[i].frame);
        look(zoom == ZOOM_MAX ? 20.5f : 22.4f,zoom == ZOOM_MAX ? .1f : 2,zoom);
        Image image = shot();
        ImageDrawImageRec(&all,image,(Rectangle){(VIEW_W-W)/2,(VIEW_H-H)/2,W,H},
                          (Vector2){2+(W+2)*(i%COLS),1+(H+2)*(i/COLS)},WHITE);
        UnloadImage(image);
    }
    keep(all,folder,name);
}

static void pictures(const char *folder)
{
    // Six gloves look alike every 20 frames, so each picture is a little further on.
    static const int turn[6] = {0,23,47,70,93,117};
    furnish(FERRIS_WHEEL);
    set_clock(36);
    keep(shot(),folder,"wheel-pier");
    stage();
    stage_ride(FERRIS_WHEEL,24,4,0);
    visitor(SPONGEBOB,24.2f,6.6f);
    keep(moments(turn,22.4f,2,ZOOM_HOME+1),folder,"wheel-turn");

    // Lift, cloud, second hill, basin, spiral and the last bend.
    static const int round[6] = {100,176,276,304,388,492};
    furnish(ROLLERCOASTER);
    set_clock(276);
    keep(shot(),folder,"coaster-pier");
    decorate(STREET_LIGHT,deck(19,8));
    decorate(STREET_LIGHT,deck(28,8));
    game.sky_ticks = NIGHT;
    keep(shot(),folder,"pier-night");
    stage();
    stage_ride(ROLLERCOASTER,20,2,0);
    keep(moments(round,19,1,ZOOM_HOME),folder,"coaster-lap");
    group(folder,"riders-day",ZOOM_HOME+1,false);
    group(folder,"riders-night",ZOOM_HOME+1,true);
    group(folder,"riders-200",ZOOM_MAX,false);
}

static void clip(const char *folder, RideKind kind)
{
    CHECK(kind < RIDE_KINDS);
    furnish(kind);
    const int count = art.cast->rides[kind].clips[0].count, turns = count < 300 ? 3 : 1;
    for (int i = 0; i < turns*count; ++i) {
        set_clock(i);
        char name[16];
        snprintf(name,sizeof name,"%04d",i);
        keep(shot(),folder,name);
    }
}

// One tick on foot, with the stride that goes with it.
static void step(int who, Vector2 to)
{
    Walker *w = &game.walkers[who];
    Gait *gait = &game.gait[who];
    const Vector2 v = {to.x-w->position.x,to.y-w->position.y};
    const float dist = hypotf(v.x,v.y);
    const bool walking = dist > .0001f && dist < .25f;
    gait->step = walking ? v : (Vector2){0};
    gait->speed = walking ? 26*dist : 0; // Frames of the clip per cell, for SpongeBob.
    gait->distance += gait->speed;
    gait->weight = fminf(1,fmaxf(0,gait->weight+(walking ? .22f : -.16f)));
    if (walking) w->left = v.x < v.y;
    w->position = to;
}

static Vector2 between(Vector2 a, Vector2 b, float t)
{
    t = fminf(1,fmaxf(0,t));
    return (Vector2){a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t};
}

// SpongeBob walks up to the doorstep, takes a ride and leaves. The street's own
// fade is staged, since walking belongs to the rules.
static void trip_moment(int from, int t)
{
    enum { PACE = 24 }; // Ticks per cell.
    const Cell c = placed[0].at;
    const Vector2 door = {c.x+1,c.y+1}, doorstep = {c.x+2,c.y+1}, corner = {c.x+3,c.y+1}, far = {c.x+3,c.y+5};
    const int to = from+RIDE_TICKS, before = from-DOOR_TICKS-t, after = t-to-DOOR_TICKS;
    Walker *w = &game.walkers[SPONGEBOB];
    w->phase = STROLL;
    if (before > PACE) step(SPONGEBOB,between(corner,far,(before-PACE)/(4.f*PACE)));
    else if (before > 0) step(SPONGEBOB,between(doorstep,corner,before/(float)PACE));
    else if (after > PACE) step(SPONGEBOB,between(corner,far,(after-PACE)/(4.f*PACE)));
    else if (after > 0) step(SPONGEBOB,between(doorstep,corner,after/(float)PACE));
    else {
        w->phase = t < to ? ENTER_HOUSE : EXIT_HOUSE;
        w->doorway = t < to ? (t < from ? DOOR_TICKS+t-from : DOOR_TICKS) : t-to;
        const float in = w->doorway/(float)DOOR_TICKS;
        step(SPONGEBOB,between(doorstep,door,t < to ? in : 1-in));
    }
    w->cell = (Cell){(int)roundf(w->position.x),(int)roundf(w->position.y)};
    ride_at(SPONGEBOB,from,t);
}

// The middle of the five minutes is cut out. The clips of the wheel and of
// everyone standing around repeat after 360 ticks, so nothing jumps.
static void trip_clip(const char *folder)
{
    enum { FROM = 2003, WALK = 5*24+DOOR_TICKS, CUT = 24*360 };
    furnish(FERRIS_WHEEL);
    trip.ride = 0;
    for (int i = 0, t = FROM-WALK; t < FROM+RIDE_TICKS+WALK; ++i, ++t) {
        if (t == FROM+150) t += CUT;
        trip_moment(FROM,t);
        char name[16];
        snprintf(name,sizeof name,"%04d",i);
        keep(shot(),folder,name);
    }
}

static int compare_times(const void *p, const void *q)
{
    double x = *(const double *)p, y = *(const double *)q;
    return (x > y)-(x < y);
}

// Reading one pixel back waits for the GPU, so this is the cost of the whole frame.
static double frame_time(void)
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

static void timings(int width, int height)
{
    enum { WARM = 20, FRAMES = 1200 }; // Of each kind, taken in turns.
    static double ms[3][FRAMES]; // Without, with, and the difference of two neighbors.
    static const struct { const char *name; float a; int zoom, ticks; } views[] = {
        {"minimum zoom",25,ZOOM_MIN,MIDDAY}, {"100%",25,ZOOM_HOME,MIDDAY},
        {"100%, night",25,ZOOM_HOME,NIGHT}, {"out of view",-50,ZOOM_HOME,MIDDAY}
    };
    CHECK(resize(width,height));
    for (int k = 0; k <= RIDE_KINDS; ++k) { // The last one is the wheel again, with somebody aboard.
        const RideKind kind = k == RIDE_KINDS ? FERRIS_WHEEL : (RideKind)k;
        furnish(kind);
        if (k == RIDE_KINDS) ride_at(SPONGEBOB,0,RIDE_TICKS/2);
        for (int v = 0; v < 4; ++v) {
            game.sky_ticks = views[v].ticks;
            look(views[v].a,3,views[v].zoom);
            for (int i = 0; i < 2*(WARM+FRAMES); ++i) {
                // Every other frame is a little slower by itself, so every other pair swaps.
                const bool with = (i ^ i/2) & 1;
                total = with;
                ++game.clock.ticks;
                double spent = frame_time();
                if (i >= 2*WARM) ms[with][i/2-WARM] = spent;
            }
            for (int i = 0; i < FRAMES; ++i) ms[2][i] = ms[1][i]-ms[0][i];
            for (int i = 0; i < 3; ++i) qsort(ms[i],FRAMES,sizeof ms[i][0],compare_times);
            printf("%4dx%-4d  %-13s  %-12s  without %.3f ms, with %.3f ms, extra %+.3f ms (medians); 95th %.3f, %.3f\n",
                   width,height,k == RIDE_KINDS ? "with a rider" : rides[k].name,views[v].name,
                   ms[0][FRAMES/2],ms[1][FRAMES/2],ms[2][FRAMES/2],
                   ms[0][FRAMES*95/100],ms[1][FRAMES*95/100]);
        }
    }
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    const char *mode = argc > 1 ? argv[1] : "";
    const bool numbers = argc == 2 && !strcmp(mode,"--measure"), time = argc == 4 && !strcmp(mode,"--time");
    const bool review = argc == 3 && !strcmp(mode,"--pictures"), film = argc == 4 && !strcmp(mode,"--clip");
    const bool visit = argc == 3 && !strcmp(mode,"--trip");
    CHECK(argc == 1 || numbers || time || review || film || visit);
    static Cast models;
    for (int i = 0; i < RIDE_KINDS; ++i)
        CHECK(rig_load(&models.rides[i],TextFormat("assets/desktop/rigs/%s.rig",rides[i].name)));
    if (numbers) measure(&models);
    if (argc == 1) {
        boxes(&models);
        wheel_seats(&models);
        trips(&models);
        speeds(&models);
        loaded(&models);
        sampled(&models);
    }
    for (int i = 0; i < RIDE_KINDS; ++i) rig_free(&models.rides[i]);
    if (numbers) return EXIT_SUCCESS;

    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Rides");
    if (!IsWindowReady()) {
        fprintf(stderr,"No display: skipped the checks that look at pictures\n");
        return 77;
    }
    view = viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    if (review) pictures(argv[2]);
    else if (film) clip(argv[2],atoi(argv[3]));
    else if (visit) trip_clip(argv[2]);
    else if (time) timings(atoi(argv[2]),atoi(argv[3]));
    else {
        SetTraceLogCallback(listen);
        dressed_riders();
        loops();
        lap();
        riders();
        own_cell();
        comes_and_goes();
        side_by_side();
        clicks();
        clocked();
        hidden_behind();
        shadowed();
        after_dark();
        outing_behind();
        in_a_menu();
        window_sizes();
    }
    art_sync_civilians(&art,NULL,false);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return EXIT_SUCCESS;
}
