/* Use one motion sample for the course, the seated actors and the impact.
 * The menu uses the original Boat1 frame; the map boat turns in ground space. */
#include "game.h"
#include "render/lighting.h"
#include "render/outfit_art.h"

#include <math.h>

static void figure(Texture2D t, Rectangle box, bool mirror, float portion)
{
    DrawTexturePro(t,(Rectangle){0,0,mirror ? -t.width : t.width,t.height*portion},
                   box,(Vector2){0},0,WHITE);
}

static void stroke(Vector2 a, Vector2 b, float weight, Color ink)
{
    DrawLineEx(a,b,weight,ink);
    DrawCircleV(a,weight*.5f,ink);
    DrawCircleV(b,weight*.5f,ink);
}

static float seconds(const Game *g)
{
    return (g->clock.ticks % (SIM_HZ*600)+g->clock.remainder)/SIM_HZ;
}

// A local, square ground plane in isometric pixels. The two straights run
// parallel to the school door. The road and the wheels share this projection.
typedef struct { Vector2 center; float zoom, mirror, turn; } Campus;
enum { MID = 65, STRAIGHT = 126, RADIUS = 37, LAP_SECONDS = 10 };
static const Color navy = {33,52,75,255}, paint = {255,250,222,255}, red = {224,62,47,255};

int campus_size(const Game *g, Object o, int flipped)
{
    (void)flipped; // The course is square; only a new location needs a new footprint.
    int i = day_lot_index(&g->day,SCHOOL_LOT);
    if (i >= 0 && i < g->town.count && g->town.objects[i].x == o.x && g->town.objects[i].y == o.y)
        return town_footprint(&g->town,footprints,i).w;
    return CAMPUS_SIZE;
}

static Campus campus(const Game *g, Object o, int size, int flipped)
{
    double mid = (size-1)*.5;
    return (Campus){cell_screen(g->camera,o.x+mid,o.y+mid),
                    zoom_scale(g->camera.zoom)*size/CAMPUS_SIZE,
                    (flipped & 1) ? -1 : 1,(flipped & 2) ? -1 : 1};
}

// Rotate both ground axes for the rear views. Only mirroring swaps the
// handedness of the seats. Height and the isometric squash apply afterward.
static Vector2 course_vector(Campus c, float a, float b, float scale)
{
    float unit = c.turn*scale*.70710678f;
    return (Vector2){c.mirror*(a-b)*unit,(a+b)*unit};
}

static Vector2 ground(Campus c, float a, float b)
{
    Vector2 offset = course_vector(c,a,b,c.zoom);
    return (Vector2){c.center.x+offset.x,c.center.y+offset.y*.5f};
}

Vector2 school_base(const Game *g, Object o, int size, int flipped)
{
    return ground(campus(g,o,size,flipped),-70,-14);
}

static void tri(Vector2 a, Vector2 b, Vector2 c, Color color)
{
    if ((b.x-a.x)*(c.y-a.y) > (b.y-a.y)*(c.x-a.x)) DrawTriangle(a,c,b,color);
    else DrawTriangle(a,b,c,color);
}

static void quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color color)
{
    tri(a,b,c,color);
    tri(c,d,a,color);
}

static void paving(Campus c, float a, float b, float w, float h, Color color)
{
    quad(ground(c,a,b),ground(c,a+w,b),ground(c,a+w,b+h),ground(c,a,b+h),color);
}

// Distance along the lane, with the same outward normal on both curbs.
typedef struct { float a,b,da,db; } Lane;
static Lane lane(float distance)
{
    float half = STRAIGHT + PI*RADIUS;
    float side = distance < half ? 1 : -1;
    float u = distance < half ? distance : distance-half;
    if (u < STRAIGHT) return (Lane){MID-side*RADIUS,side*(u-STRAIGHT/2),0,side};
    float angle = (u-STRAIGHT)/RADIUS;
    float x = side*cosf(angle), y = side*sinf(angle);
    return (Lane){MID-x*RADIUS,side*STRAIGHT/2+y*RADIUS,y,x};
}

static float smooth(float u)
{
    u = fminf(1,fmaxf(0,u));
    return u*u*(3-2*u);
}

LessonPose lesson_pose(const Game *g)
{
    LessonPose p = {.time=seconds(g),.impact=-1};
    p.steer = .32f*sinf(2.4f*p.time);
    if (g->day.school.kind != DRIVING || !g->day.school.ticks) return p;

    // Choose a different approach from each group of four laps. The first
    // mishap is on lap one or two. Sampling never consumes a wish or meal roll.
    const float detour = 3.6f, block = 4*LAP_SECONDS+detour;
    const float length = 2*(STRAIGHT+PI*RADIUS), speed = length/LAP_SECONDS;
    double elapsed = (double)g->clock.ticks - (double)g->lesson_start + g->clock.remainder;
    float time = g->day.school.travel ? 0 : (float)(fmax(0,elapsed)/SIM_HZ);
    unsigned group = (unsigned)(time/block);
    unsigned draw = g->lesson_seed + 0x9e3779b9u*group;
    draw = (draw ^ (draw>>16))*0x7feb352du;
    draw ^= draw>>15;
    int lap = 1 + (int)(draw % (group ? 4u : 2u));
    float local = time-group*block;
    // Take the wrong turn at the start of the straight. A 60° arc and
    // short run across the tiled apron put the bow at the door (-31,-13).
    float u = local - (lap*LAP_SECONDS-47/speed);
    float path = local - (u >= detour ? detour : 0);
    float distance = fmodf(49+path*speed,length);
    Lane s = lane(distance);
    float arc = fmodf(distance,length*.5f);
    p.steer = .15f*sinf(time*3) + .78f*smooth((arc-STRAIGHT+13)/20)*smooth((length*.5f-arc)/15);
    if (u >= 0 && u < detour) {
        const float hit = .95f, reverse = 2.28f, radius = 25;
        // Tangent-continuous turn in, bump, spring back, then back out on
        // the same arc. Keep the wheels on the ground through the recoil.
        float progress = u < hit ? u/hit : 1-smooth((u-reverse)/(detour-reverse));
        float travel = progress*(radius*PI/3+19.7f);
        float turn = fminf(PI/3,travel/radius);
        float run = travel-radius*turn;
        s = (Lane){3+radius*cosf(turn)-run*sinf(turn),-61+radius*sinf(turn)+run*cosf(turn),
                   -sinf(turn),cosf(turn)};
        p.steer = -.92f*smooth(u/.22f)*smooth((detour-u)/.3f);
        if (u >= hit) {
            float t = p.impact = u-hit;
            float spring = expf(-5.4f*t);
            float kick = 4*(1-spring*cosf(15*t))*smooth((reverse-u)/.7f);
            s.a -= s.da*kick;
            s.b -= s.db*kick;
            p.jolt = sinf(t*19)*expf(-4.3f*t);
            p.steer *= .4f + .6f*smooth((u-reverse)/.4f);
            p.puff = smooth((t-.06f)/.33f)*(1-smooth((t-1.30f)/.61f));
        }
    }
    p.a=s.a; p.b=s.b; p.da=s.da; p.db=s.db;
    return p;
}

static Vector2 margin(Campus c, Lane pos, float r)
{
    return ground(c,pos.a-r*pos.db,pos.b+r*pos.da);
}

static void stripe(Campus c, Lane a, Lane b, float from, float to, Color color)
{
    quad(margin(c,a,from),margin(c,a,to),margin(c,b,to),margin(c,b,from),color);
}

static void cone(Campus c, float a, float b)
{
    Vector2 p = ground(c,a,b);
    float z = c.zoom;
    DrawEllipseV(p,7*z,3*z,(Color){96,56,28,140});
    paving(c,a-4,b-4,9,9,(Color){168,60,21,255});
    tri((Vector2){p.x,p.y-15*z},(Vector2){p.x-5*z,p.y},(Vector2){p.x+5*z,p.y},
        (Color){255,132,27,255});
    DrawLineEx((Vector2){p.x-2.8f*z,p.y-6*z},(Vector2){p.x+2.8f*z,p.y-6*z},3*z,paint);
}

void draw_course(const Game *g, Object o, int size, int flipped, bool preview)
{
    Campus c = campus(g,o,size,flipped);
    Rectangle view = view_bounds();
    if (c.center.x < view.x-190*c.zoom || c.center.x > view.x+view.width+190*c.zoom ||
        c.center.y < view.y-100*c.zoom || c.center.y > view.y+view.height+100*c.zoom) return;
    // Narrow concrete apron and a tiled path from the actual door.
    paving(c,-129,-81,116,137,(Color){164,127,81,255});
    paving(c,-129,-81,112,133,(Color){233,202,145,255});
    paving(c,-44,-60,56,64,(Color){132,103,71,255});
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 3; ++j) paving(c,-43+13*i,-59+j*21,12,20,paint);
    const Color asphalt = {83,101,118,255};
    const float length = 2*(STRAIGHT+PI*RADIUS);
    enum { SEGMENTS = 144 };
    Lane a = lane(0);
    for (int i = 0; i < SEGMENTS; ++i) {
        Lane b = lane(length*(i+1)/SEGMENTS);
        stripe(c,a,b,-29,30,navy);
        stripe(c,a,b,-27,28,(i/4)%2 ? red : paint);
        stripe(c,a,b,-23,23,asphalt);
        stripe(c,a,b,-22,-20,(Color){162,184,190,255});
        stripe(c,a,b,20,22,(Color){162,184,190,255});
        if (i%6 < 3) stripe(c,a,b,-1.5f,1.5f,(Color){255,220,82,255});
        a = b;
    }
    paving(c,-2,-59,14,61,asphalt);
    for (int i = 0; i < 7; ++i) {
        paving(c,8+i*6,7,6,6,i%2 ? navy : paint);
        paving(c,8+i*6,13,6,6,i%2 ? paint : navy);
    }
    if (preview) return;
    for (int i = -1; i <= 1; ++i) cone(c,MID,53*i);
    cone(c,-7,34);
    cone(c,-13,-73);
}

// The supplied Boat1 view faces only down-left. Use its white hull, blue
// stripe, bench and glass as a rotating profile for the on-map lesson.
typedef struct { Vector2 center, forward; float z; } Boat;

static Vector2 aboard(Boat car, float along, float across, float high)
{
    Vector2 d = car.forward;
    return (Vector2){car.center.x+(along*d.x-across*d.y)*car.z,
                     car.center.y+((along*d.y+across*d.x)*.5f-high)*car.z};
}

static void instructor(const Art *art, Vector2 seat, float z, bool left, LessonPose p, bool mask)
{
    if (p.puff < .10f) {
        draw_seated(art,SCHOOL_TEACHER,seat,z*(1+.6f*p.puff),left,mask);
        return;
    }
    float wobble = 3.8f*sinf(18*p.impact)*expf(-2*p.impact);
    float w = z*(24+p.puff*(20+wobble)), h = z*(26+p.puff*(17-wobble));
    seat.x += (left ? 1 : -1)*z*7*p.puff;
    figure(art->ui[UI_PUFFED],(Rectangle){seat.x-w/2,seat.y-h,w,h},left,.92f);
    if (p.impact < .85f) {
        for (int i = -1; i <= 1; ++i)
            stroke((Vector2){seat.x+i*6*z,seat.y-h-2*z},
                   (Vector2){seat.x+i*10*z,seat.y-h-8*z},2*z,paint);
    }
}

void lesson_preview(const Game *g, const Art *art, Rectangle box)
{
    LessonPose p = lesson_pose(g);
    float s = fminf(box.width/300,box.height/254);
    float x = box.x+box.width/2-131*s, y = box.y+box.height-174*s;
    Texture2D boat = art->ui[UI_BOAT];
    DrawEllipseV((Vector2){x+128*s,y+145*s},126*s,28*s,(Color){0,20,45,100});
    figure(boat,(Rectangle){x,y,263*s,173*s},false,1);
    instructor(art,(Vector2){x+181*s,y+46*s},s*2.7f,true,p,false);
    draw_seated(art,SCHOOL_DRIVER,(Vector2){x+105*s,y+68*s},s*3.15f,true,false);
    // Restore the foreground glass, bow and white rail over the riders.
    for (int i = 0; i < 263; i+=2) {
        float top = i < 65 ? 110-.92f*i : i < 125 ? 50+.46f*(i-65) : 103-.47f*(i-125);
        int w = i == 262 ? 1 : 2;
        DrawTexturePro(boat,(Rectangle){i,top,w,173-top},
                       (Rectangle){x+i*s,y+top*s,w*s,(173-top)*s},(Vector2){0},0,WHITE);
    }
}

static void collision(Campus c, float t)
{
    if (t < 0 || t > .96f) return;
    float z = c.zoom;
    Vector2 at = ground(c,-31,-13);
    at.y -= z*15;
    if (t < .39f) {
        float radius = z*(16+14*smooth(t/.12f))*smooth((.39f-t)/.21f);
        for (int layer = 0; layer < 3; ++layer) {
            Color color = layer == 0 ? navy : layer == 1 ? GOLD : paint;
            float size = radius*(1-layer*.23f);
            for (int i = 0; i < 16; ++i) {
                float a = PI*i/8, b = a+PI/8;
                float r = size*(i%2 ? .4f : 1), s = size*(i%2 ? 1 : .4f);
                tri(at,(Vector2){at.x+r*cosf(a),at.y+r*sinf(a)},
                    (Vector2){at.x+s*cosf(b),at.y+s*sinf(b)},color);
            }
        }
    }
    for (int i = 0; i < 9; ++i) {
        float angle = PI*(.94f+i*.145f);
        float length = (23+(i%4)*12)*z*(.3f+smooth(t/.7f));
        Vector2 center = {at.x+length*cosf(angle),at.y+length*sinf(angle)-27*t*z};
        float r = z*(2+i%4)*smooth((.96f-t)/.35f);
        DrawCircleV(center,r,(Color){125,225,249,168});
        DrawRing(center,r*.76f,r,0,360,16,WHITE);
        DrawCircleV((Vector2){center.x-r*.24f,center.y-r*.35f},r*.21f,WHITE);
    }
}

static void bench(Boat car, float along, float across, Vector2 seat)
{
    // Ribbed red cushions and raised backs, inset below the gunwale.
    float z = car.z;
    Color seam = {79,39,56,255};
    Vector2 a = aboard(car,along-8,across-9,12), b = aboard(car,along-8,across+9,12);
    Vector2 c = aboard(car,along-10,across+9,22), d = aboard(car,along-10,across-9,22);
    quad(a,b,c,d,(Color){162,49,53,255});
    stroke(c,d,1.8f*z,seam);
    stroke(a,d,1.5f*z,seam);
    stroke(b,c,1.5f*z,seam);
    for (int i = -1; i <= 1; i++)
        stroke(aboard(car,along-8,across+i*4,12),aboard(car,along-10,across+i*4,22),z,seam);
    DrawEllipseV(seat,10*z,4*z,seam);
    DrawEllipseV((Vector2){seat.x,seat.y-z},9*z,3*z,(Color){225,72,61,255});
}

static void drive(const Game *g, const Art *art, Campus c, bool mask)
{
    LessonPose pos = lesson_pose(g);
    float z = c.zoom;
    Boat car = {ground(c,pos.a,pos.b),course_vector(c,pos.da,pos.db,1),z};
    static const Vector2 hull[] = {{-29,-12},{-24,-15},{12,-15},{23,-12},{30,-6},{34,0},
                                   {30,6},{23,12},{12,15},{-24,15},{-29,12}};
    enum { N = sizeof hull/sizeof hull[0] };
    Vector2 edge[N];
    for (int i = 0; i < N; ++i)
        edge[i] = aboard(car,hull[i].x,hull[i].y,0);
    for (int i = 0; i < N; ++i)
        tri(car.center,edge[i],edge[(i+1)%N],(Color){21,31,43,123});
    for (int i = -1; i <= 1; i+=2) {
        for (int j = -1; j <= 1; j+=2) {
            Vector2 hub = aboard(car,17*i,13*j,5);
            DrawCircleV(hub,5*z,(Color){16,22,32,255});
            DrawCircleV(hub,2*z,LIGHTGRAY);
        }
    }
    Vector2 deck = aboard(car,0,0,17);
    for (int i = 0; i < N; ++i) {
        Vector2 a = edge[i], b = edge[(i+1)%N];
        a.y -= 17*z;
        b.y -= 17*z;
        tri(deck,a,b,(Color){96,52,55,255});
        stroke(a,b,1.6f*z,navy);
    }
    for (int i = 2; i < 8; ++i)
        tri(aboard(car,15,0,17),aboard(car,hull[i].x,hull[i].y,17),
            aboard(car,hull[i+1].x,hull[i+1].y,17),WHITE);
    Vector2 l = aboard(car,17,-13,17), r = aboard(car,17,13,17);
    Vector2 tl = aboard(car,15,-12,22), tr = aboard(car,15,12,22);
    if (car.forward.y <= 0) {
        quad(l,r,tr,tl,(Color){76,208,238,214});
        stroke(tl,tr,1.3f*z,navy);
    }
    bool left = car.forward.x < 0;
    float side = 5*c.mirror;
    // Stagger the seats toward the visible sides, including the head-on
    // portions of each bend. Sort by the projected seat, not travel sign.
    Vector2 driver = aboard(car,9,side,12), teacher = aboard(car,-15,-side,12);
    bench(car,-15,-side,teacher);
    bench(car,9,side,driver);
    if (teacher.y <= driver.y) instructor(art,teacher,z,left,pos,mask);
    draw_seated(art,SCHOOL_DRIVER,driver,z,left,mask);
    if (teacher.y > driver.y) instructor(art,teacher,z,left,pos,mask);
    if (car.forward.y > 0) {
        quad(l,r,tr,tl,(Color){90,216,239,130});
        stroke(tl,tr,1.3f*z,navy);
    }
    for (int i = 0; i < N; ++i) {
        Vector2 a = edge[i], b = edge[(i+1)%N];
        if (a.x < b.x) continue; // Only the near gunwale covers the passengers.
        Vector2 foot = {a.x,a.y-8*z}, end = {b.x,b.y-8*z};
        a.y -= 17*z;
        b.y -= 17*z;
        quad(a,b,end,foot,(Color){235,243,255,255});
        stroke(foot,end,3.8f*z,navy);
        stroke(foot,end,1.8f*z,(Color){28,145,213,255});
        stroke(a,b,1.5f*z,navy);
    }
    Vector2 flag = aboard(car,29,0,26);
    stroke(aboard(car,29,0,17),flag,1.4f*z,navy);
    tri(flag,aboard(car,22,0,24),aboard(car,29,0,21),red);
    collision(c,pos.impact);
}

void draw_driving_mask(const Game *g, const Art *art, Object o, int size, int facing)
{
    drive(g,art,campus(g,o,size,facing),true);
}

static float pupil_height(int who)
{
    return who == REG ? 74 : who == SQUIDWARD || who == SQUILLIAM || who == KEVIN ? 71 :
           who == BILL || who == LENNY ? 66 : 58;
}

void draw_school_trip(const Game *g, const Art *art)
{
    SchoolJob job = g->day.school;
    if (job.kind == FIELD_TRIP && !job.travel) return;
    int lot = school_lot(job.kind);
    int index = day_lot_index(&g->day,lot);
    if (index < 0 || g->moving == index || index >= g->town.count) return;
    Object o = g->town.objects[index];
    Footprint f = town_footprint(&g->town,footprints,index);
    if (job.kind == DRIVING) {
        drive(g,art,campus(g,o,f.w,g->town.flipped[index]),false);
        return;
    }
    int count = 0;
    for (uint64_t mask = job.members; mask; mask &= mask-1) ++count;
    float arriving = job.travel/(float)CLASS_TRAVEL;
    if (job.kind == FIELD_TRIP) {
        // File up the ramp one at a time, then leave the timer on the building.
        int facing = g->town.flipped[index];
        Vector2 door = building_door(o,facing);
        float side = facing & 2 ? -1 : 1;
        float z = zoom_scale(g->camera.zoom);
        int row = 0;
        for (int who = 0; who < RESIDENT_COUNT; ++who) {
            if (!(job.members & resident_bit(who))) continue;
            float step = arriving*count - row++;
            if (step <= 0 || step >= 1.8f) continue;
            float distance = side*step*1.2f;
            Vector2 feet = cell_screen(g->camera,door.x+(facing & 1 ? 0 : distance),
                                       door.y+(facing & 1 ? distance : 0));
            float h = pupil_height(who)*z*fminf(1,.5f+step);
            float opacity = fminf(1,fminf(1.8f-step,step)*2.5f);
            DrawEllipseV(feet,17*z,4*z,ColorAlpha((Color){49,43,76,255},.35f*opacity));
            draw_actor(art,who,(Rectangle){feet.x-h*.46f,feet.y-h,h*.92f,h},
                       facing == 0 || facing == 3,ColorAlpha(WHITE,opacity));
        }
        return;
    }
    Vector2 point = cell_screen(g->camera,o.x+.5f*(f.w-1),o.y+.5f*(f.h-1));
    float z = zoom_scale(g->camera.zoom), t = seconds(g);
    int row = 0;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (!(job.members & resident_bit(who))) continue;
        float x = point.x + (row-(count-1)*.5f)*(49+65*arriving)*z;
        float y = point.y + (44+63*arriving-3*fabsf(sinf(t*(arriving ? 10 : 3)+row)))*z;
        float h = pupil_height(who)*z;
        Rectangle box = {x-h*.46f,y-h,h*.92f,h};
        DrawEllipseV((Vector2){x,y},19*z,5*z,(Color){49,43,76,85});
        draw_actor(art,who,box,row>=count/2,WHITE);
        if (!arriving && job.kind == COMPLAINT && ((int)(t*.85f)%2 == row)) {
            DrawEllipseV((Vector2){x,y-h-23*z},24*z,17*z,WHITE);
            DrawCircleV((Vector2){x+4*z,y-h-5*z},4*z,WHITE);
            Rectangle head = {x-10*z,y-h-35*z,20*z,24*z}, src = picture_face(&g->day,SPONGEBOB);
            if (src.width) {
                Texture2D tex = resident_picture(art,&g->day,SPONGEBOB,FACE_NORMAL);
                float width = head.height*src.width/src.height;
                DrawTexturePro(tex,src,(Rectangle){x-width/2,head.y,width,head.height},(Vector2){0},0,WHITE);
            } else figure(art->people[SPONGEBOB],head,false,.75f);
        }
        ++row;
    }
}
