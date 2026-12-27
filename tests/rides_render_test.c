/* The Glove World rides on the boardwalk (HEX-301).
 *
 *   rides_render_test                      silent checks in a hidden window
 *   rides_render_test --measure            boxes and seats over a whole loop
 *   rides_render_test --time WIDTH HEIGHT  what each ride adds to a frame
 *   rides_render_test --pictures FOLDER    review images
 *   rides_render_test --clip FOLDER KIND   frames for a film, 30 a second
 *
 * No audio device and no save files. Without a display only the checks that need
 * no window run, and CTest reports the test as skipped. */
#include "pier.h"
#include "render/rides.c"

/* ---- checks without a window ------------------------------------------------ */

typedef struct { float left, top, right, bottom; } Reach;

static Vector2 skinned(const RigVertex *v, const RigMatrix *pose, RideKind kind)
{
    float p[2] = {0};
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 2; ++i)
            for (int k = 0; k < 4; ++k) p[i] += pose[v->joints[j]].m[i][k]*v->local[j][k];
    return (Vector2){rides[kind].scale*(p[0]-rides[kind].foot.x),rides[kind].scale*(rides[kind].foot.y-p[1])};
}

// Everything a ride touches in one loop, in pixels at 100% zoom from the middle of its lot.
static Reach reach(const RigData *r, RideKind kind)
{
    Reach m = {INFINITY,INFINITY,-INFINITY,-INFINITY};
    for (int f = 0; f < 2*r->clips[0].count; ++f) {
        RigMatrix pose[48];
        rig_sample(r,0,.5f*f,pose);
        for (int i = 0; i < 3*r->triangles; ++i) {
            Vector2 p = skinned(&r->points[r->indices[i]],pose,kind);
            m = (Reach){fminf(m.left,p.x),fminf(m.top,p.y),fmaxf(m.right,p.x),fmaxf(m.bottom,p.y)};
        }
    }
    return m;
}

static void boxes(const Cast *cast)
{
    for (int k = 0; k < RIDE_KINDS; ++k) {
        const Rectangle b = rides[k].box;
        const Reach m = reach(&cast->rides[k],k);
        const float spare[] = {m.left-b.x,m.top-b.y,b.x+b.width-m.right,b.y+b.height-m.bottom};
        for (int i = 0; i < 4; ++i) CHECK(spare[i] >= 0 && spare[i] < 1.5f);
        // A glove may reach a little over the corner of the lot.
        const Footprint lot = ride_lot(k,0), turned = ride_lot(k,1);
        const float corner = 16*(lot.w+lot.h);
        CHECK(lot.w == turned.h && lot.h == turned.w);
        CHECK(-b.x <= corner+8 && b.x+b.width <= corner+8);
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
        WaitTime(.05);
        for (int i = 0; i < 5; ++i) CHECK(!sim_advance(&game.clock,.02,true));
        Image paused = shot();
        CHECK(!compare(first,paused,0).most);
        CHECK(sim_advance(&game.clock,.1,false) == 3);
        Image later = shot();
        CHECK(compare(first,later,40).over > 200);
        set_clock(31);
        Image again = shot();
        CHECK(!compare(first,again,0).most);
        UnloadImage(first);
        UnloadImage(paused);
        UnloadImage(later);
        UnloadImage(again);
    }
}

static const Ride *subject;
static int figure = -1; // A resident, or the first house.

static void draw_subject(void) { draw_ride(&art,subject,ride_box(&game,subject),false); }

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

// Compare the CPU pick with the actual rendered silhouette. The filtered
// edges between opaque and clear pixels depend on the graphics driver.
static void check_picks(Image mask)
{
    const Color *pixels = mask.data;
    Rectangle box = ride_box(&game,subject);
    int empty = 0, solid = 0, misses = 0;
    for (int y = 0; y < mask.height; y += 5)
        for (int x = 0; x < mask.width; x += 5) {
            Vector2 point = {x+.5f,y+.5f};
            if (!CheckCollisionPointRec(point,box)) continue;
            int alpha = pixels[y*mask.width+x].a;
            if (alpha == EDGES) continue;
            if (alpha == CLEAR) ++empty;
            else ++solid;
            misses += ride_hit(&game,&art,subject,point) != (alpha == OPAQUE);
        }
    CHECK(empty > 20 && solid > 20 && misses*100 < empty+solid);
}

// Someone nearer than the middle of the lot covers the ride, someone farther
// away shows only through its gaps.
static void hidden_behind(void)
{
    stage();
    for (int k = 0; k < RIDE_KINDS; ++k)
        for (int facing = 0; facing < ride_facings(k); ++facing)
            for (int house = 0; house < 2; ++house)
                for (int front = 0; front < 2; ++front) {
                    stage();
                    stage_ride(k,20,2,facing);
                    subject = &placed[0];
                    const Footprint lot = ride_lot(k,facing);
                    float a = front ? 20+lot.h : 19, d = front ? 1+lot.w : 2;
                    if (house) stage_home((int)a,(int)d,0);
                    figure = house ? -1 : SPONGEBOB;
                    look(21,4,ZOOM_HOME);
                    set_clock(17);
                    if (!house) visitor(SPONGEBOB,a,d);
                    CHECK(art_sync_civilians(&art,game.city,false));
                    Image both = shot();
                    Image mask = cover(front ? draw_figure : draw_subject);
                    if (!front && !house) check_picks(mask);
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

// No part of a ride glows, and the lit windows behind it stay behind it. Only
// their soft wash falls on it, as on any other building.
static void after_dark(void)
{
    for (int k = 0; k < RIDE_KINDS; ++k)
        for (int facing = 0; facing < ride_facings(k); ++facing) {
            stage();
            stage_ride(k,20,2,facing);
            subject = &placed[0];
            look(21,4,ZOOM_HOME);
            set_clock(17);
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

// Every window shows the same ride, also at the very edge of a wide one.
static void window_sizes(void)
{
    static const struct { int width, height; } sizes[] = {
        {1280,720}, {640,360}, {1024,768}, {2560,1080}, {3840,1080}
    };
    static double usual[RIDE_KINDS][2];
    stage();
    for (int i = 0; i < 5; ++i) {
        const int w = sizes[i].width, h = sizes[i].height;
        if (!resize(w,h)) {
            fprintf(stderr,"This desktop allows no window of %dx%d: skipped\n",w,h);
            continue;
        }
        for (int k = 0; k < RIDE_KINDS; ++k)
            for (int facing = 0; facing < ride_facings(k); ++facing) {
                total = 0;
                stage_ride(k,20,2,facing);
                subject = &placed[0];
                set_clock(17);
                look(21,2,ZOOM_HOME);
                double size = filled();
                if (!i) usual[k][facing] = size;
                CHECK(fabs(size/usual[k][facing]-1) < .02);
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

static void timings(int width, int height)
{
    enum { WARM = 20, FRAMES = 1200 }; // Of each kind, taken in turns.
    static double ms[3][FRAMES]; // Without, with, and the difference of two neighbors.
    static const struct { const char *name; float a; int zoom, ticks; } views[] = {
        {"minimum zoom",25,ZOOM_MIN,MIDDAY}, {"100%",25,ZOOM_HOME,MIDDAY},
        {"100%, night",25,ZOOM_HOME,NIGHT}, {"out of view",-50,ZOOM_HOME,MIDDAY}
    };
    CHECK(resize(width,height));
    for (int k = 0; k < RIDE_KINDS; ++k) {
        furnish(k);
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
                   width,height,rides[k].name,views[v].name,ms[0][FRAMES/2],ms[1][FRAMES/2],ms[2][FRAMES/2],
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
    CHECK(argc == 1 || numbers || time || review || film);
    static Cast models;
    for (int i = 0; i < RIDE_KINDS; ++i)
        CHECK(rig_load(&models.rides[i],TextFormat("assets/desktop/rigs/%s.rig",rides[i].name)));
    if (numbers) measure(&models);
    if (argc == 1) {
        boxes(&models);
        wheel_seats(&models);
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
    else if (time) timings(atoi(argv[2]),atoi(argv[3]));
    else {
        SetTraceLogCallback(listen);
        loops();
        lap();
        clocked();
        hidden_behind();
        shadowed();
        after_dark();
        outing_behind();
        window_sizes();
    }
    art_sync_civilians(&art,NULL,false);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return EXIT_SUCCESS;
}
