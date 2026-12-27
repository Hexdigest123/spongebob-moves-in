/* The places of the Bikini Bottom Games (HEX-309).
 *
 *   sports_render_test                    silent checks in a hidden window
 *   sports_render_test --measure          the room every loop takes in its picture
 *   sports_render_test --time             what they cost in a frame
 *   sports_render_test --pictures FOLDER  review images
 *   sports_render_test --clip FOLDER N    frames for a film, 30 a second
 *   sports_render_test --one FOLDER KIND  one place at every zoom, day and night, both ways round
 *
 * No audio device and no save files. Without a display only the checks that need no
 * window run, and CTest reports the test as skipped. */
#include "editor.h"
#include "render/lighting.h"
#include "render/sports.c"

#include <stdarg.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { MIDDAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

static Game game;
static Art art;
static Viewport view;
static Rectangle part; // Of the view that a shot keeps. All of it when empty.

/* ---- a town for them --------------------------------------------------------- */

static int free_lot(const FirstDay *day, int kind)
{
    for (int i = 0; i < LOT_COUNT; ++i)
        if (lot_kinds[i] == kind && !day_placed(day,i)) return i;
    return -1;
}

// Story with everybody moved in, but not a thing on the sand yet.
static void stage(void)
{
    game_init(&game);
    const Town plan = game.town;
    FirstDay *day = &game.day;
    day_init(day);
    game.mode = STORY;
    game.sky_ticks = MIDDAY;
    game.walk_seed = 1357;
    game.bubbles = false;
    day->sectors = 0xffff;
    for (int i = 0; i < plan.count; ++i) {
        const Object o = plan.objects[i];
        const int lot = free_lot(day,o.kind);
        if (lot == SCHOOL_LOT) continue; // Its course would lie under another object.
        if (lot >= 0) day->lots[lot] = (Cell){o.x,o.y};
        else if (o.kind == KRUSTY_KRAB) day->opening[0] = (Cell){o.x,o.y};
        else if (o.kind == CONE_HOME) day->opening[1] = (Cell){o.x,o.y};
    }
    game.town = (Town){0};
    part = (Rectangle){0};
    for (int i = 0; i < RESIDENT_COUNT; ++i) game.walkers[i].position = (Vector2){-900,-900};
}

static int put(int kind, int x, int y, int facing)
{
    if (!town_place_facing(&game.town,footprints,(Object){kind,x,y},-1,facing)) {
        fprintf(stderr,"No room for %s at %d, %d\n",catalog[kind].name,x,y);
        exit(EXIT_FAILURE);
    }
    return game.town.count-1;
}

static void pave(int x, int y, int end_x, int end_y)
{
    for (; x <= end_x && y <= end_y; y == end_y ? ++x : ++y) town_path(&game.town,footprints,(Cell){x,y},true);
}

static void visitor(int who, float x, float y, bool left)
{
    Walker *w = &game.walkers[who];
    game.neighbors[who] = w->cell = (Cell){(int)roundf(x),(int)roundf(y)};
    w->position = (Vector2){x,y};
    w->left = left;
}

static void look(float x, float y, int zoom) { game.camera = (TownCamera){project(x,y),zoom}; }

static void set_clock(double ticks)
{
    game.clock.ticks = (unsigned long long)ticks;
    game.clock.remainder = ticks-(double)game.clock.ticks;
}

static void draw_world(void)
{
    draw_landscape(&game,&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
}

static Image shot_on(void (*draw)(void), Color back)
{
    pose_actors(&game,&art);
    pose_sports(&game,&art);
    BeginDrawing();
    ClearBackground(back);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    draw();
    EndMode2D();
    Image image = LoadImageFromScreen();
    EndDrawing();
    CHECK(image.width == GetRenderWidth() && image.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    if (part.width > 0) ImageCrop(&image,part);
    return image;
}

static Image shot(void) { return shot_on(draw_world,BLACK); }

// Keep just the place and the cells around it. Comparing whole pictures takes minutes
// with the sanitizers on.
static void crop_around(int index)
{
    const Rectangle b = object_box(&game,&art,game.town.objects[index],game.town.flipped[index]);
    part = GetCollisionRec((Rectangle){floorf(b.x)-100,floorf(b.y)-100,ceilf(b.width)+200,ceilf(b.height)+200},
                           (Rectangle){0,0,VIEW_W,VIEW_H});
}

// All of them around one crossing, with doors, gates and stairs toward the paths.
static void games_town(void)
{
    static const Object places[] = {
        {COLISEUM,12,11}, {DANCE_STUDIO,14,22}, {SPIN_CLASS,10,26}, {KARATE_DOJO,21,14}, {CLIMBING_WALL,19,7},
        {SWIMMING_POOL,27,13}, {VOLLEYBALL_COURT,20,20}, {TETHERBALL,27,20}, {HALF_PIPE,20,27},
        {GILDED_TORCH,19,19}
    };
    static const Object extra[] = {
        {STREET_LIGHT,17,19}, {STREET_LIGHT,17,9}, {STREET_LIGHT,11,19}, {STREET_LIGHT,7,17}, {STREET_LIGHT,19,16},
        {STREET_LIGHT,25,17}, {STREET_LIGHT,25,19}, {STREET_LIGHT,31,17}, {STREET_LIGHT,17,26}, {STREET_LIGHT,19,31},
        {STREET_LIGHT,17,33}, {STREET_LIGHT,19,25}, {BENCH,27,17}, {BENCH,13,19}, {MAILBOX,17,22},
        {HAMMOCK,23,28}, {CORAL,23,26}, {CORAL,15,29}, {CORAL,24,12}, {HAMMOCK,8,14}
    };
    stage();
    pave(3,18,35,18);
    pave(18,3,18,35);
    pave(17,23,17,23);
    pave(14,27,17,27);
    pave(22,17,22,17);
    pave(19,9,24,9);
    put(FULL_OF_HEALTH,23,6,1);
    for (size_t i = 0; i < sizeof places/sizeof *places; ++i) put(places[i].kind,places[i].x,places[i].y,0);
    for (size_t i = 0; i < sizeof extra/sizeof *extra; ++i) put(extra[i].kind,extra[i].x,extra[i].y,0);
    static const struct { int who; float x, y; bool left; } people[] = {
        {SPONGEBOB,18,20,true}, {PATRICK,18,24.5f,true}, {SQUIDWARD,14.5f,18,false}, {SANDY,22,17.8f,true},
        {KRABS,18,8.2f,true}, {LARRY,29,18,true}, {PLANKTON,18,28,false}, {PUFF,9,18,false}
    };
    for (size_t i = 0; i < sizeof people/sizeof *people; ++i)
        visitor(people[i].who,people[i].x,people[i].y,people[i].left);
    look(17.6f,17.2f,ZOOM_HOME);
}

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

/* ---- checks without a window ------------------------------------------------------ */

typedef struct { float left, top, right, bottom; } Room;

// What a loop leaves free around it, in pixels at 100% zoom.
static Room room(const RigData *r, int kind)
{
    static Vector3 points[2048];
    const float w = catalog[kind].width, h = models[kind-CLIMBING_WALL].height;
    Room free = {w,h,w,h};
    for (int f = 0; f < 2*r->clips[0].count; ++f) {
        stand(r,kind,0,.5f*f,points);
        for (int i = 0; i < 3*r->triangles; ++i) {
            const Vector3 p = points[r->indices[i]];
            CHECK(fabsf(p.z) < 1);
            free = (Room){fminf(free.left,p.x/FINE),fminf(free.top,p.y/FINE),
                          fminf(free.right,w-p.x/FINE),fminf(free.bottom,h-p.y/FINE)};
        }
    }
    return free;
}

// Mirrored views need a box that is symmetrical around the lot, so one side may have more room.
static void boxes(const RigData *rigs)
{
    for (int kind = CLIMBING_WALL; kind <= SWIMMING_POOL; ++kind) {
        if (!sports_model(kind)) continue;
        const Room r = room(&rigs[kind-CLIMBING_WALL],kind);
        CHECK(r.left >= 1 && r.top >= 1 && r.right >= 1 && r.bottom >= 1);
        CHECK(fminf(r.left,r.right) < 4 && r.top < 4 && r.bottom < 4);
    }
}

// The step from the end of a loop to its start is no larger than any other.
static void loops(const RigData *rigs)
{
    static Vector3 points[3][2048];
    for (int kind = CLIMBING_WALL; kind <= SWIMMING_POOL; ++kind) {
        if (!sports_model(kind)) continue;
        const RigData *r = &rigs[kind-CLIMBING_WALL];
        const int count = r->clips[0].count;
        float most = 0, wrap = 0;
        for (int f = 0; f < count; ++f) {
            stand(r,kind,0,f,points[0]);
            stand(r,kind,0,f+1,points[1]);
            stand(r,kind,1,f,points[2]);
            for (int i = 0; i < 3*r->triangles; ++i) {
                const Vector3 a = points[0][r->indices[i]], b = points[1][r->indices[i]], c = points[2][r->indices[i]];
                const float step = hypotf(a.x-b.x,a.y-b.y);
                if (f == count-1) wrap = fmaxf(wrap,step);
                else most = fmaxf(most,step);
                CHECK(fabsf(a.x+c.x-FINE*catalog[kind].width) < .01f && a.y == c.y && a.z == c.z);
            }
        }
        CHECK(most > 0 && wrap <= most*1.001f);
    }
}

// A test of the rules clicks on them without loading a picture.
static void unloaded(void)
{
    static const Art none;
    stage();
    const int coliseum = put(COLISEUM,14,14,1);
    look(16,16,ZOOM_HOME);
    const Rectangle box = object_box(&game,&none,game.town.objects[coliseum],1);
    CHECK(pick_object(&game,&none,(Vector2){box.x+.5f*box.width,box.y+.5f*box.height}) == coliseum);
}

/* ---- checks in a hidden window ------------------------------------------------------ */

static int subject, figure; // An object of the town. A resident, or from RESIDENT_COUNT on another object

static void draw_thing(int index)
{
    const Object o = game.town.objects[index];
    const int facing = game.town.flipped[index];
    const bool written = facing && art.reverse[o.kind].id;
    const Texture2D t = written ? art.reverse[o.kind] : art.objects[o.kind];
    DrawTexturePro(t,(Rectangle){0,0,facing && !written ? -t.width : t.width,t.height},
                   object_box(&game,&art,o,facing),(Vector2){0},0,WHITE);
}

static void draw_subject(void) { draw_thing(subject); }

static void draw_figure(void)
{
    if (figure >= RESIDENT_COUNT) draw_thing(figure-RESIDENT_COUNT);
    else draw_actor(&art,figure,resident_box(&game,figure),game.walkers[figure].left,WHITE);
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

static Difference inside(Image mask, Image p, Image q, int allowed, long *size)
{
    Difference found = {0};
    const Color *m = mask.data, *a = p.data, *b = q.data;
    *size = 0;
    for (int i = 0; i < mask.width*mask.height; ++i) {
        if (m[i].a != OPAQUE) continue;
        ++*size;
        int step = apart(a[i],b[i]);
        if (step > found.most) found.most = step;
        found.over += step > allowed;
    }
    return found;
}

static long filled(Texture2D t, bool rim)
{
    Image i = LoadImageFromTexture(t);
    const Color *p = i.data;
    long count = 0;
    CHECK(p && i.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    for (int y = 0; y < i.height; ++y)
        for (int x = 0; x < i.width; ++x) {
            const bool edge = !x || !y || x == i.width-1 || y == i.height-1;
            count += p[y*i.width+x].a > 128;
            if (rim && edge) CHECK(!p[y*i.width+x].a);
        }
    UnloadImage(i);
    return count;
}

static bool written_kind(int kind)
{
    return kind == DANCE_STUDIO || kind == SPIN_CLASS || kind == COLISEUM || kind == KARATE_DOJO ||
           kind == FULL_OF_HEALTH;
}

static bool lit_kind(int kind) { return written_kind(kind) || kind == GILDED_TORCH; }

// Menus show these pictures before a place has ever stood in the town.
static void ready(void)
{
    for (int kind = CLIMBING_WALL; kind <= GILDED_TORCH; ++kind) {
        const long size = filled(art.objects[kind],sports_model(kind));
        CHECK(size > 20000);
        CHECK(lit_kind(kind) == (art.glass[kind].id != 0));
        CHECK(written_kind(kind) == (art.reverse[kind].id != 0));
        if (written_kind(kind)) CHECK(labs(filled(art.reverse[kind],sports_model(kind))-size) < size/200);
        if (!lit_kind(kind)) continue;
        const long light = filled(art.glass[kind],sports_model(kind));
        CHECK(light > 2000 && light < size/2);
        if (sports_model(kind)) CHECK(labs(filled(art.glass_reverse[kind],true)-light) < light/50);
    }
}

// Only the writing differs from a mirrored picture.
static void written(void)
{
    static const struct { int kind; long least, most; } share[] = { // In thousandths of the picture
        {KARATE_DOJO,2,7}, {COLISEUM,2,7}, {SPIN_CLASS,30,90}, {DANCE_STUDIO,40,110}, {FULL_OF_HEALTH,15,60}
    };
    for (size_t i = 0; i < sizeof share/sizeof *share; ++i) {
        Image plain = LoadImageFromTexture(art.objects[share[i].kind]);
        Image reverse = LoadImageFromTexture(art.reverse[share[i].kind]);
        ImageFlipHorizontal(&plain);
        const Color *a = plain.data, *b = reverse.data;
        long changed = 0, size = 0;
        for (int j = 0; j < plain.width*plain.height; ++j) {
            CHECK(abs(a[j].a-b[j].a) < 3);
            size += a[j].a == 255;
            changed += a[j].a == 255 && apart(a[j],b[j]) > 40;
        }
        CHECK(changed*1000 >= share[i].least*size && changed*1000 <= share[i].most*size);
        UnloadImage(plain);
        UnloadImage(reverse);
    }
}

// The town's clock alone moves a place, in the Sandbox as well.
static void clocked(void)
{
    for (int kind = CLIMBING_WALL; kind <= GILDED_TORCH; ++kind)
        for (int facing = 0; facing < 2; ++facing) {
            stage();
            if (facing) game.mode = SANDBOX;
            subject = put(kind,14,14,facing);
            look(15,15,ZOOM_HOME);
            set_clock(31);
            Image first = shot();
            for (int i = 0; i < 5; ++i) CHECK(!sim_advance(&game.clock,.02,true));
            Image paused = shot();
            CHECK(!compare(first,paused,0).most);
            CHECK(sim_advance(&game.clock,.1,false)+sim_advance(&game.clock,.1,false) == 6);
            Image later = shot();
            CHECK((compare(first,later,40).over > 60) == sports_model(kind));
            set_clock(31);
            Image again = shot();
            CHECK(!compare(first,again,0).most);
            if (sports_model(kind)) { // Months into a town
                const int count = art.sports->places[kind-CLIMBING_WALL].rig.clips[0].count;
                game.clock.ticks += 1000000ull*count;
                Image much_later = shot();
                CHECK(!compare(first,much_later,0).most);
                UnloadImage(much_later);
            }
            UnloadImage(first);
            UnloadImage(paused);
            UnloadImage(later);
            UnloadImage(again);
        }
}

// Customers step onto the slab in front of the shop's doors, both ways round.
static void doorway(void)
{
    for (int facing = 0; facing < 2; ++facing) {
        stage();
        subject = put(FULL_OF_HEALTH,14,14,facing);
        look(15,15,ZOOM_HOME);
        const Vector2 sill = building_door(game.town.objects[subject],facing);
        const Vector2 at = cell_screen(game.camera,sill.x,sill.y);
        const float nearest = facing ? sill.y : sill.x;
        CHECK(nearest > 15.5f && nearest < 16.5f);
        Image day = shot();
        const Color slab = GetImageColor(day,(int)at.x,(int)at.y);
        CHECK(slab.r > 215 && slab.r-slab.b < 28); // Whiter than any sand
        UnloadImage(day);
        // At night they stand in front of the light, not in it.
        visitor(SPONGEBOB,sill.x,sill.y,!facing);
        game.walkers[SPONGEBOB].phase = ENTER_HOUSE;
        game.walkers[SPONGEBOB].doorway = 1;
        game.sky_ticks = NIGHT;
        const Rectangle body = resident_box(&game,SPONGEBOB);
        Texture2D *glass = &art.glass[FULL_OF_HEALTH];
        const unsigned int light = glass->id;
        Image lit = shot();
        glass->id = 0;
        Image unlit = shot();
        glass->id = light;
        ImageCrop(&lit,(Rectangle){body.x+.3f*body.width,body.y+.25f*body.height,.4f*body.width,.4f*body.height});
        ImageCrop(&unlit,(Rectangle){body.x+.3f*body.width,body.y+.25f*body.height,.4f*body.width,.4f*body.height});
        CHECK(lit.width > 10 && lit.height > 10 && !compare(lit,unlit,0).most);
        UnloadImage(lit);
        UnloadImage(unlit);
    }
}

// A click hits what is there at this moment, and nothing else.
static void clicks(void)
{
    for (int kind = CLIMBING_WALL; kind <= GILDED_TORCH; ++kind)
        for (int facing = 0; facing < 2; ++facing) {
            stage();
            subject = put(kind,14,14,facing);
            const Footprint lot = oriented(footprints[kind],facing);
            look(14+.5f*(lot.w-1)-1.5f,14+.5f*(lot.h-1)-1.5f,ZOOM_HOME);
            const Rectangle box = object_box(&game,&art,game.town.objects[subject],facing);
            const int moments = sports_model(kind) ? 5 : 1;
            crop_around(subject);
            long hits = 0, open = 0, swept = 0;
            for (int i = 0; i < moments; ++i) {
                set_clock(sports_model(kind) ? i*art.sports->places[kind-CLIMBING_WALL].rig.clips[0].count/5. : 0);
                Image mask = cover(draw_subject);
                for (int y = (int)box.y; y < box.y+box.height; y += 4)
                    for (int x = (int)box.x; x < box.x+box.width; x += 4) {
                        const int seen = GetImageColor(mask,x-(int)part.x,y-(int)part.y).a;
                        const bool hit = pick_object(&game,&art,(Vector2){x+.5f,y+.5f}) == subject;
                        hits += seen == OPAQUE && hit;
                        open += seen == OPAQUE && !hit;
                        swept += seen == CLEAR && hit;
                    }
                UnloadImage(mask);
            }
            // An edge may round differently from one graphics driver to the next.
            CHECK(hits > 150*moments && open*500 < hits && swept*500 < hits);
            CHECK(pick_object(&game,&art,(Vector2){box.x+3,box.y+box.height-3}) != subject);
        }
}

// Residents and corals by turns on the cells around the lot. What is nearer than the place
// covers it, and what is farther away shows only past it. The same goes for its lights at night.
static void in_order(void)
{
    for (int kind = CLIMBING_WALL; kind <= GILDED_TORCH; ++kind)
        for (int facing = 0; facing < 2; ++facing) {
            const Footprint lot = oriented(footprints[kind],facing);
            long covers[2] = {0};
            for (int j = 0; j < 2*(lot.w+lot.h); ++j) {
                const int side = j/2 < lot.w ? 1 : 0, i = side ? j/2 : j/2-lot.w;
                const bool front = j & 1, walks = (i+side+front+facing) & 1;
                const int x = side ? 14+i : front ? 14+lot.w : 13, y = side ? front ? 14+lot.h : 13 : 14+i;
                stage();
                subject = put(kind,14,14,facing);
                look(14+.5f*(lot.w-1)-1,14+.5f*(lot.h-1)-1,ZOOM_HOME);
                set_clock(17+13*i);
                if (walks) visitor(LARRY,x,y,i & 1);
                figure = walks ? LARRY : RESIDENT_COUNT+put(CORAL,x,y,0);
                crop_around(subject);
                Image mask = cover(front ? draw_figure : draw_subject);
                for (int night = 0; night < 2; ++night) {
                    game.sky_ticks = night ? NIGHT : MIDDAY;
                    const Town town = game.town;
                    const Vector2 at = game.walkers[LARRY].position;
                    Image both = shot();
                    // Take away the one behind.
                    if (front || !walks) CHECK(town_remove(&game.town,front ? subject : figure-RESIDENT_COUNT));
                    else game.walkers[LARRY].position.x = -900;
                    Image alone = shot();
                    long size;
                    // The soft glow of the neon falls on people as well, but not its light itself.
                    const Difference d = inside(mask,both,alone,front && night ? 75 : 0,&size);
                    CHECK(size > 600 && !d.over);
                    covers[front] += compare(both,alone,20).over;
                    game.town = town;
                    game.walkers[LARRY].position = at;
                    UnloadImage(both);
                    UnloadImage(alone);
                }
                UnloadImage(mask);
            }
            CHECK(covers[0] > 1000 && covers[1] > 1000); // They do meet.
        }
}

// The shadow of a building moves from the left in the morning to the right in the evening.
// The two courts are painted on the ground and have none.
static void shadowed(void)
{
    for (int kind = CLIMBING_WALL; kind <= GILDED_TORCH; ++kind) {
        const bool flat = kind == TETHERBALL || kind == VOLLEYBALL_COURT;
        double middle[2] = {0};
        CHECK(flat == !art.shadow[kind].id && flat == !catalog[kind].shadow);
        for (int evening = 0; evening < 2 && !flat; ++evening) {
            stage();
            subject = put(kind,14,14,0);
            const Footprint lot = footprints[kind];
            look(14+.5f*(lot.w-1),14+.5f*(lot.h-1),ZOOM_HOME);
            game.sky_ticks = evening ? DAYLIGHT_TICKS-60*SIM_HZ : 60*SIM_HZ;
            Image mask = cover(draw_subject), with = shot();
            game.town.count = 0;
            Image without = shot();
            const Color *m = mask.data, *a = with.data, *b = without.data;
            long count = 0;
            for (int i = 0; i < mask.width*mask.height; ++i) {
                // Only the shade on bare sand. Plants grow back where a place was.
                const int step = apart(a[i],b[i]);
                if (m[i].a != CLEAR || step < 3 || step > 60 || b[i].r < 190 || a[i].r > b[i].r) continue;
                middle[evening] += i%mask.width;
                ++count;
            }
            CHECK(count > 1000);
            middle[evening] /= count;
            UnloadImage(mask);
            UnloadImage(with);
            UnloadImage(without);
        }
        CHECK(flat || middle[1] > middle[0]+8);
    }
}

// Four places, the shop and the torch shine in their own colors. No part of the others glows.
static void after_dark(void)
{
    for (int kind = CLIMBING_WALL; kind <= GILDED_TORCH; ++kind)
        for (int facing = 0; facing < 2; ++facing) {
            stage();
            subject = put(kind,14,14,facing);
            const Footprint lot = oriented(footprints[kind],facing);
            look(14+.5f*(lot.w-1)-1,14+.5f*(lot.h-1)-1,ZOOM_HOME);
            set_clock(17);
            Image mask = cover(draw_subject), day = shot();
            game.sky_ticks = NIGHT;
            Image dark = shot();
            const Color *m = mask.data, *d = day.data, *n = dark.data;
            long bright = 0, size = 0;
            for (int i = 0; i < mask.width*mask.height; ++i) {
                if (m[i].a != OPAQUE) continue;
                ++size;
                // The night is blue. A lamp shows in red and green.
                bright += n[i].r > d[i].r/2+24 || n[i].g > d[i].g/2+44;
            }
            CHECK(lit_kind(kind) ? bright*100 > size && bright*5 < 3*size : !bright);
            UnloadImage(mask);
            UnloadImage(day);
            UnloadImage(dark);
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

// The pictures are the same in every window, and no window gives them a warning.
static void window_sizes(void)
{
    static const struct { int width, height; } sizes[] = {{1280,720}, {640,360}, {1024,768}, {2560,1080}};
    Image usual[PLACES][2] = {{{0}}};
    for (int i = 0; i < 4; ++i) {
        const int w = sizes[i].width, h = sizes[i].height;
        if (!resize(w,h)) {
            fprintf(stderr,"This desktop allows no window of %dx%d: skipped\n",w,h);
            continue;
        }
        games_town();
        game.sky_ticks = NIGHT;
        set_clock(23);
        UnloadImage(shot());
        for (int j = 0; j < PLACES; ++j)
            for (int light = 0; light < 2; ++light) {
                const Texture2D t = light ? art.glass[CLIMBING_WALL+j] : art.objects[CLIMBING_WALL+j];
                if (!t.id) continue;
                Image now = LoadImageFromTexture(t);
                if (usual[j][light].data) {
                    CHECK(!memcmp(usual[j][light].data,now.data,4ul*now.width*now.height));
                    UnloadImage(now);
                } else usual[j][light] = now;
            }
        rlCheckErrors();
        CHECK(!complaints);
    }
    for (int j = 0; j < 2*PLACES; ++j) if (usual[j/2][j%2].data) UnloadImage(usual[j/2][j%2]);
    CHECK(resize(VIEW_W,VIEW_H));
}

/* ---- numbers, pictures and timings ------------------------------------------------------ */

static void measure(const RigData *rigs)
{
    for (int kind = CLIMBING_WALL; kind <= SWIMMING_POOL; ++kind) {
        if (!sports_model(kind)) continue;
        const RigData *r = &rigs[kind-CLIMBING_WALL];
        const Room free = room(r,kind);
        printf("%-17s %3d bones, %4d triangles, %3d ticks, %3.0f x %3d, free %5.1f left, %4.1f above, %5.1f right, %4.1f below\n",
               catalog[kind].name,r->bones,r->triangles,r->clips[0].count,catalog[kind].width,
               models[kind-CLIMBING_WALL].height,free.left,free.top,free.right,free.bottom);
    }
}

static int compare_times(const void *p, const void *q)
{
    double x = *(const double *)p, y = *(const double *)q;
    return (x > y)-(x < y);
}

// Reading one pixel back waits for the GPU, so this is the cost of the whole frame.
static double frame_time(bool posed)
{
    double from = GetTime();
    pose_actors(&game,&art);
    if (posed) pose_sports(&game,&art);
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

// Frames that pose all eight models, against the same frames with their last poses.
static void timings(void)
{
    enum { WARM = 20, FRAMES = 1200 };
    static double ms[3][FRAMES]; // Without, with, and the difference of two neighbors
    games_town();
    for (int night = 0; night < 2; ++night) {
        game.sky_ticks = night ? NIGHT : MIDDAY;
        for (int i = 0; i < 2*(WARM+FRAMES); ++i) {
            // Every other frame is a little slower by itself, so every other pair swaps.
            const bool with = (i ^ i/2) & 1;
            ++game.clock.ticks;
            const double spent = frame_time(with);
            if (i >= 2*WARM) ms[with][i/2-WARM] = spent;
        }
        for (int i = 0; i < FRAMES; ++i) ms[2][i] = ms[1][i]-ms[0][i];
        for (int i = 0; i < 3; ++i) qsort(ms[i],FRAMES,sizeof ms[i][0],compare_times);
        printf("%s: without %.3f ms, with %.3f ms, extra %+.3f ms (medians); 95th %.3f, %.3f\n",
               night ? "Night" : "Day",ms[0][FRAMES/2],ms[1][FRAMES/2],ms[2][FRAMES/2],
               ms[0][FRAMES*95/100],ms[1][FRAMES*95/100]);
    }
}

static void keep(Image image, const char *folder, const char *name)
{
    CHECK(ExportImage(image,TextFormat("%s/%s.png",folder,name)));
    UnloadImage(image);
}

static void build_page(void)
{
    draw_world();
    menus(&game,&art,true);
}

static void pictures(const char *folder)
{
    games_town();
    set_clock(36);
    keep(shot(),folder,"1-games-day");
    game.sky_ticks = NIGHT;
    keep(shot(),folder,"2-games-night");

    game_init(&game);
    game.sky_ticks = MIDDAY;
    editor_action(&game,(Action){ACT_BUILD,0});
    editor_action(&game,(Action){ACT_TAB,SEASONS_TAB});
    int page = 0;
    while (page < season_count && strcmp(season_pages[page].name,"Games")) ++page;
    CHECK(page < season_count);
    for (int i = 0; i < season_sheets(page); ++i) {
        editor_action(&game,(Action){ACT_SEASON_SHEET,season_first(page)+i});
        keep(shot_on(build_page,BLACK),folder,TextFormat("3-games-sheet-%d",i+1));
    }
}

// The residents take their own steps, while the town's clock moves the places. Night falls
// quickly after two thirds.
static void clip(const char *folder, int count)
{
    games_town();
    for (int i = 0; i < count; ++i) {
        set_clock(i);
        game.sky_ticks = (int)Lerp(MIDDAY,NIGHT,Clamp((i-count*2/3)/45.f,0,1));
        char name[16];
        snprintf(name,sizeof name,"%04d",i);
        keep(shot(),folder,name);
        animate_steps(&game,1);
    }
}

// In the middle of the view, on bare sand.
static void one(const char *folder, int kind)
{
    const Texture2D t = art.objects[kind];
    const float up = (catalog[kind].anchor-.5f)*catalog[kind].width*t.height/t.width/32;
    for (int night = 0; night < 2; ++night)
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom)
            for (int facing = 0; facing < 2; ++facing) {
                stage();
                put(kind,14,14,facing);
                for (int i = 0; i < 2*TOWN_SIZE*TOWN_SIZE; ++i)
                    day_clear(&game.day,(Cell){i/2%TOWN_SIZE,i/2/TOWN_SIZE},i%2);
                const Footprint lot = oriented(footprints[kind],facing);
                look(14+.5f*(lot.w-1)-up,14+.5f*(lot.h-1)-up,zoom);
                set_clock(36);
                game.sky_ticks = night ? NIGHT : MIDDAY;
                keep(shot(),folder,TextFormat("%d-%d%s%s",kind-CLIMBING_WALL,(int)(100*zoom_scale(zoom)),
                                              night ? "-night" : "",facing ? "-mirrored" : ""));
            }
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    const char *mode = argc > 1 ? argv[1] : "";
    const bool numbers = argc == 2 && !strcmp(mode,"--measure"), single = argc == 4 && !strcmp(mode,"--one");
    const bool review = argc == 3 && !strcmp(mode,"--pictures"), film = argc == 4 && !strcmp(mode,"--clip");
    const bool clocks = argc == 2 && !strcmp(mode,"--time");
    CHECK(argc == 1 || numbers || single || review || film || clocks);
    static RigData rigs[PLACES];
    for (int i = 0; i < PLACES; ++i)
        if (models[i].name) CHECK(rig_load(&rigs[i],TextFormat("assets/desktop/rigs/%s.rig",models[i].name)));
    if (numbers) measure(rigs);
    if (argc == 1) {
        boxes(rigs);
        loops(rigs);
        unloaded();
    }
    for (int i = 0; i < PLACES; ++i) rig_free(&rigs[i]);
    if (numbers) return EXIT_SUCCESS;

    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Games");
    if (!IsWindowReady()) {
        fprintf(stderr,"No display: skipped the checks that look at pictures\n");
        return 77;
    }
    view = viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    if (review) pictures(argv[2]);
    else if (film) clip(argv[2],atoi(argv[3]));
    else if (single) one(argv[2],CLIMBING_WALL+atoi(argv[3]));
    else if (clocks) timings();
    else {
        SetTraceLogCallback(listen);
        ready();
        written();
        clocked();
        doorway();
        clicks();
        in_order();
        shadowed();
        after_dark();
        window_sizes();
    }
    art_unload(&art);
    CloseWindow();
    return EXIT_SUCCESS;
}
