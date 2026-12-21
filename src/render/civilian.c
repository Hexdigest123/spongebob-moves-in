/* A street fish drawn in a 53 x 78 frame. Keep the head, feet and fins in
 * their own coordinate systems so the ink follows the joints at any zoom. */
#include "render/civilian.h"

#include <math.h>
#include <raymath.h>
#include <rlgl.h>

typedef struct { Vector2 origin, x, y; Color tint; } Plane;
typedef struct { unsigned skin, shade, light, fin, ray, shirt, hem, stripe; } Palette;

static const Palette colors[] = {
    {0xffb449,0xe47537,0xffdb8a,0xf46247,0xb33e38,0x249ea7,0x11657b,0xffe6a0},
    {0x76d7c7,0x38a5aa,0xb7f2ce,0x398ac3,0x2a5999,0xf67851,0xb44240,0xffdc83},
    {0xeaa4d5,0xbf69a7,0xffdae0,0x9762c1,0x673f98,0x4666ae,0x2d3879,0x8befd3},
    {0xff9273,0xd95654,0xffc694,0xbc4876,0x8c315e,0x437ab1,0x244984,0x93edf1},
    {0x99b9fa,0x627fd3,0xd5e4ff,0x7062c1,0x463d90,0xf29a39,0xb7532d,0xffedac},
    {0xc6de61,0x75b453,0xf2f9aa,0x29b588,0x157b71,0xb95b8d,0x7d3469,0xffdbc0}
};

enum { INK = 0x332139, PUPIL = 0x20172a, CREAM = 0xfff9df, WHITE_EYE = 0xfffefa };

static Vector2 point(Plane p, float x, float y)
{
    return (Vector2){p.origin.x+x*p.x.x+y*p.y.x,p.origin.y+x*p.x.y+y*p.y.y};
}

static Plane joint(Plane p, float x, float y, float angle, float sx, float sy)
{
    Vector2 a = Vector2Rotate((Vector2){sx,0},angle), b = Vector2Rotate((Vector2){0,sy},angle);
    Plane q = {.origin=point(p,x,y),.tint=p.tint};
    p.origin = (Vector2){0};
    q.x = point(p,a.x,a.y);
    q.y = point(p,b.x,b.y);
    return q;
}

static void paint(Plane p, unsigned rgb)
{
    Color c = ColorTint(GetColor((rgb<<8)|255),p.tint);
    rlColor4ub(c.r,c.g,c.b,c.a);
}

// Keep front faces in both facings, including along the inside of curves.
static void triangle(Vector2 a, Vector2 b, Vector2 c)
{
    if ((b.x-a.x)*(c.y-a.y) > (b.y-a.y)*(c.x-a.x)) {
        Vector2 temp = c;
        c = b;
        b = temp;
    }
    rlVertex2f(a.x,a.y);
    rlVertex2f(b.x,b.y);
    rlVertex2f(c.x,c.y);
}

// Quadratic contours alternate knots and controls. A filled contour ends
// with the control back to its first knot; (x,y) is its interior fan point.
#define PATH(...) (const Vector2[]){__VA_ARGS__}, (int)(sizeof((const Vector2[]){__VA_ARGS__})/sizeof(Vector2))
static void path(Plane p, unsigned fill, unsigned edge, float width, float x, float y,
                 const Vector2 *v, int count)
{
    enum { STEPS = 6 };
    Vector2 center = point(p,x,y);
    rlCheckRenderBatchLimit(9*STEPS*(count/2));
    rlBegin(RL_TRIANGLES);
    // Ink the entire edge last. Interleaving fill and outline nicks the
    // inside edge where the contour turns sharply (fins, toes and lips).
    for (int stroke = 0; stroke <= 1; ++stroke) {
        if (!(stroke ? edge : fill)) continue;
        paint(p,stroke ? edge : fill);
        Vector2 last = point(p,v[0].x,v[0].y), outer = {0}, inner = {0};
        for (int i = 0; i+1 < count; i += 2) {
            Vector2 a = v[i], b = v[i+1], c = v[(i+2)%count];
            int first = stroke && i == 0 ? 0 : 1;
            for (int j = first; j <= STEPS; ++j) {
                float t = (float)j/STEPS;
                Vector2 u = Vector2Lerp(a,b,t), z = Vector2Lerp(b,c,t), q = Vector2Lerp(u,z,t);
                if (!stroke) {
                    Vector2 next = point(p,q.x,q.y);
                    triangle(center,last,next);
                    last = next;
                    continue;
                }
                Vector2 dir = Vector2Subtract(z,u);
                if (j == STEPS && (i+3 < count || fill))
                    dir = Vector2Subtract(v[(i+3)%count],b);
                if (!j && fill) dir = Vector2Subtract(b,v[count-1]);
                float d = width*.5f/fmaxf(.001f,Vector2Length(dir));
                Vector2 l = point(p,q.x-dir.y*d,q.y+dir.x*d);
                Vector2 r = point(p,q.x+dir.y*d,q.y-dir.x*d);
                if (j) {
                    triangle(outer,inner,l);
                    triangle(r,l,inner);
                }
                outer = l;
                inner = r;
            }
        }
    }
    rlEnd();
}

static void curve(Plane p, unsigned ink, float width, float x, float y, float u, float v, float a, float b)
{
    path(p,0,ink,width,0,0,PATH({x,y},{u,v},{a,b}));
}

static void oval(Plane p, unsigned color, float x, float y, float w, float h)
{
    // A unit circle in the local plane also gives the eye whites their tilt.
    static const Vector2 ring[] = {
        {1,0},{.966f,.259f},{.866f,.5f},{.707f,.707f},{.5f,.866f},{.259f,.966f},
        {0,1},{-.259f,.966f},{-.5f,.866f},{-.707f,.707f},{-.866f,.5f},{-.966f,.259f},
        {-1,0},{-.966f,-.259f},{-.866f,-.5f},{-.707f,-.707f},{-.5f,-.866f},{-.259f,-.966f},
        {0,-1},{.259f,-.966f},{.5f,-.866f},{.707f,-.707f},{.866f,-.5f},{.966f,-.259f},{1,0}
    };
    Vector2 c = point(p,x,y), a = point(p,x+w,y);
    int n = (int)(sizeof ring/sizeof *ring)-1;
    rlCheckRenderBatchLimit(n*3);
    rlBegin(RL_TRIANGLES);
    paint(p,color);
    for (int i = 1; i <= n; ++i) {
        Vector2 b = point(p,x+w*ring[i].x,y+h*ring[i].y);
        triangle(c,a,b);
        a = b;
    }
    rlEnd();
}

typedef struct {
    Plane root, body, head;
    Vector2 lip;
    float width, time, sway, bob, reach, bite, chew, sip, smile, blink, glance;
    int face, crest, pattern;
    bool walk, enter;
    Palette palette;
} Fish;

static float ease(float f, float a, float b)
{
    float u = Clamp((f-a)/(b-a),0,1);
    return u*u*(3-2*u);
}

static float beat(float f, float a, float b)
{
    float u = Clamp((f-a)/(b-a),0,1);
    return 4*u*(1-u);
}

static Fish pose_fish(Rectangle box, uint32_t seed, bool left, FishPose pose, float phase, Color tint)
{
    // Mix once, independently of town random streams or the animation clock.
    seed ^= seed>>16;
    seed *= 0x9e3779b9u;
    seed ^= seed>>15;
    Fish r = {0};
    r.palette = colors[seed%(sizeof colors/sizeof *colors)];
    r.face = (seed>>4)&3;
    r.crest = (seed>>9)%3;
    r.pattern = (seed>>14)%3;
    r.width = .92f+.05f*((seed>>20)&3);
    r.root = (Plane){{box.x+(left ? box.width : 0),box.y},{(left ? -1 : 1)*box.width/53,0},
                     {0,box.height/78},tint};
    r.enter = pose == FISH_ENTER;
    r.walk = pose == FISH_WALK || r.enter;
    r.time = phase-floorf(phase);
    float t = 2*PI*r.time, f = 50*r.time, breath = sinf(t);
    r.sway = r.walk ? cosf(t-.16f) : .12f*breath;
    if (pose == FISH_EAT) {
        r.bite = beat(f,1,8)+beat(f,13,21);
        r.chew = beat(f,8,13)+beat(f,21,26);
        r.reach = ease(f,0,4)-ease(f,17,26);
    } else if (pose == FISH_SIP) {
        r.sip = ease(f,1,5)-ease(f,24,29);
        r.reach = ease(f,0,5)-ease(f,23,30);
        r.chew = beat(f,7,13)+beat(f,17,23);
    }
    if (pose == FISH_EAT || pose == FISH_SIP) {
        r.smile = beat(f,26,47);
        r.blink = fmaxf(r.chew,beat(f,28,38));
        r.glance = r.reach;
    } else if (!r.walk) {
        r.blink = beat(f,34,37);
        r.glance = ease(f,10,14)-ease(f,23,26);
    }
    r.bob = r.walk ? 1.15f*cosf(2*t-.55f) : .64f*breath;
    float dip = 2.4f*r.bite+1.35f*r.chew-1.6f*r.smile;
    float lean = r.enter ? .105f : r.walk ? .035f : .012f*breath+.055f*r.bite-.042f*r.smile;
    r.body = joint(r.root,25,55+r.bob,lean,r.width,1-.015f*dip);
    r.body.origin = point(r.body,-25,-55);
    r.head = joint(r.body,26,34+.56f*dip+.36f*r.bob,.014f*r.sway+.035f*r.bite,1/r.width,1);
    r.head.origin = point(r.head,-26,-34);
    r.lip = (Vector2){41.5f+.35f*r.face+3.1f*r.sip,27.5f+.85f*r.bite+.35f*r.chew};
    return r;
}

Vector2 civilian_mouth(Rectangle box, uint32_t appearance, bool left, FishPose pose, float phase)
{
    Fish r = pose_fish(box,appearance,left,pose,phase,WHITE);
    return point(r.head,r.lip.x,r.lip.y);
}

static void leg(Fish r, bool near)
{
    Palette c = r.palette;
    float f = r.time+(near ? 0 : .5f);
    f -= floorf(f);
    // Plant for half a stride, tracking backwards at street speed. The
    // opposite foot peels off its toes, folds under the knee and swings by.
    float swing = ease(f,.5f,1), lift = beat(f,.5f,1);
    float travel = f < .5f ? 1-4*f : 2*swing-1;
    float angle = .48f*beat(f,.35f,.78f)-.23f*(beat(f,.8f,1.12f)+beat(f,-.2f,.12f));
    float x = near ? 20 : 31, y = near ? 72 : 70.7f;
    if (r.walk) {
        x = (near ? 22.4f : 28.1f)+(r.enter ? 6.7f : 8.5f)*travel;
        y -= (r.enter ? 8 : 5.4f)*lift+fmaxf(8*sinf(angle),-2*sinf(angle));
    } else lift = angle = 0;
    float hip = near ? 20 : 30, knee = .5f*(hip+x)+.65f+5.4f*lift;
    float mid = (55+r.bob+y)/2;
    Vector2 a = {hip,55+r.bob}, b = {knee,mid}, end = {x,y};
    unsigned skin = near ? c.skin : c.shade;
    path(r.root,0,INK,6.3f,0,0,PATH(a,b,end));
    path(r.root,0,skin,4.1f,0,0,PATH(a,b,end));
    Plane shoe = joint(r.root,x,y,angle,near ? 1 : .93f,1);
    path(shoe,skin,INK,1.15f,3,2,PATH({-2.6f,-.7f},{-.4f,-2.5f},{2.5f,-.4f},
         {10,-.3f},{10.2f,2.4f},{10.1f,5.3f},{6.7f,5.1f},{2,5.4f},{-2.1f,4.5f},{-3.6f,3.8f}));
    oval(shoe,skin,0,-.8f,2,1.65f);
    curve(shoe,near ? c.shade : c.ray,1.05f,-2.4f,3.3f,1,4.6f,8.7f,4);
    curve(shoe,INK,.85f,6.8f,1.2f,9,1.9f,8,4.1f);
    curve(shoe,INK,.85f,4.9f,1.7f,6.7f,2.5f,5.8f,4.5f);
}

static void shirt(Fish r)
{
    Plane p = r.body;
    Palette c = r.palette;
    path(p,0x364971,INK,1.35f,25,55,PATH({13,51},{24,48},{37.6f,51},{38,57},{33,59.7f},
         {25,63.9f},{17,59.7f},{13,57.5f}));
    curve(p,0x6683a6,1.4f,26,60.3f,34,59.8f,35.9f,55);
    curve(p,INK,1,29,55,29.8f,58.4f,28.8f,60.6f);
    path(p,c.shirt,INK,1.4f,26,44,PATH({14,31.8f},{24,28},{35.5f,34.2f},
         {40,41},{39.1f,52.8f},{30,57.6f},{12,53.8f},{10.5f,43}));
    // Contrasting piping and one of three woven bands across the chest.
    if (r.pattern == 0) {
        curve(p,c.stripe,4.2f,13,43.8f,24,47.5f,38.2f,43);
        curve(p,c.hem,1.45f,13,47.3f,26,51,38.3f,46.6f);
    } else if (r.pattern == 1) {
        curve(p,c.hem,5.7f,13,49,26,52,38.2f,42.7f);
        curve(p,c.stripe,2.7f,13,47.7f,26,50.7f,38,41.4f);
    } else {
        for (int i = 0; i < 2; ++i) {
            float y = 44+4*i;
            curve(p,c.stripe,1.9f,13,y,26,y+3.5f,38,y-1);
        }
    }
    curve(p,c.hem,1.8f,12.7f,52.2f,28,55.8f,38.6f,51.2f);
    path(p,c.hem,0,0,15,44,PATH({14,34},{18,35},{17,44},{16,49},{19,54},{13,53.4f},
         {12.6f,52},{11.5f,44}));
    path(p,CREAM,INK,1,26,37,PATH({17,33},{26,34},{36,34.6f},{35,38},{32,41.3f},
         {31,40.5f},{29.7f,38.3f},{28,39.6f},{25.7f,41.9f},{20,39}));
    oval(p,INK,30,43.2f,1.1f,1.1f);
    oval(p,CREAM,30,43.1f,.66f,.66f);
}

static void fin(Fish r, bool near)
{
    Palette c = r.palette;
    float x = near ? 15.6f : 35.6f, y = 37;
    float dx = near ? -4.1f-8.6f*r.sway : 5.3f+6.8f*r.sway;
    if (r.walk && near) dx = -.6f-9.4f*r.sway;
    // Swing to the same street coordinates across shoulder widths.
    if (r.walk) dx = (x+dx-25)/r.width+25-x;
    float dy = 20.8f-.024f*dx*dx;
    if (r.enter && !near) {
        dx = (21.9f+1.5f*r.sway)/r.width+25-x;
        dy = 2.5f+3*r.sway;
    }
    if (r.reach > 0) {
        // Bring the near fan under the meal and the far one up behind it.
        float grip = 26+(r.lip.x-26)/r.width;
        dx = Lerp(dx,grip-x+(near ? -.4f : 3.6f),r.reach);
        dy = Lerp(dy,(near ? 5.4f : 1.5f)+2.4f*r.sip+3*r.chew,r.reach);
    }
    Plane p = joint(r.body,x,y,-atan2f(dx,dy),near ? 1 : .93f,1);
    float h = hypotf(dx,dy), w = 3.9f+.35f*r.crest;
    float bow = near ? 4*r.reach : 0;
    unsigned skin = near ? c.skin : c.shade;
    path(p,skin,INK,1.25f,-.5f*bow,h*.6f,PATH({-2.1f,3},{-2.1f-bow,h*.65f},{-w,h-2.1f},
         {-w-.7f,h+1.3f},{-1.5f,h+.55f},{0,h+2.3f},{1.4f,h+.5f},
         {w+.5f,h+1.1f},{w,h-1.8f},{2-bow,h*.65f},{2.1f,3},{0,1}));
    curve(p,near ? c.light : c.skin,1.2f,1,5,1.1f-bow,h*.65f,2.7f,h-2);
    for (int i = -1; i <= 1; i += 2)
        curve(p,c.ray,.94f,.6f*i,h-5,1.1f*i,h-2,1.4f*i,h+.35f);
    path(p,near ? c.shirt : c.hem,INK,1.25f,0,2,PATH({-4,5},{-5,-3.3f},{0,-3.3f},
         {4,-3.3f},{4,5},{0,6.6f}));
    curve(p,c.stripe,1.55f,-3.55f,3.1f,0,4.4f,3.45f,3);
}

static void dorsal(Fish r)
{
    Palette c = r.palette;
    Plane p = r.head;
    float back = 2.4f*r.crest+.8f*r.sway;
    float flare = r.crest == 0 ? -.7f : r.crest == 2 ? 1.75f : 0;
    path(p,c.fin,INK,1.35f,16,15,PATH({26,10},{20,1},{7+back,4.6f},{5+back,5.3f},
         {11+back,10},{1+flare,9.5f},{7+flare,18.1f},{.3f+flare,21.5f},{5+back,29.3f},
         {8,32},{15,31},{20,16}));
    curve(p,c.ray,1.3f,11+back,10,16,10.5f,19,14);
    curve(p,c.ray,1.25f,7+flare,18,11,17,14.4f,19.5f);
    curve(p,c.ray,1.15f,6.6f+flare,24.3f,8+flare,22,12,22.4f);
    curve(p,c.light,1.3f,9.3f+back,5.6f,15.3f+back,4.2f,20.8f,6.6f);
    oval(p,c.light,7.9f+flare,13,1.22f,1.32f);
    if (!r.crest) oval(p,c.light,5.3f,21.8f,1,1);
}

static void eye(Fish r, bool near)
{
    float s = (r.face&1) ? .55f : 0;
    float x = near ? 28.5f-s : 38.7f, y = near ? 16.9f : 16.25f;
    float w = near ? 6.55f+s : 5.4f, h = (near ? 6.9f : 6.4f)-.23f*(r.face&2);
    float open = 1-r.blink;
    Plane p = joint(r.head,x,y,near ? -.15f : -.21f,1,1);
    if (open < .25f) {
        curve(p,INK,1.5f,1-w,1.2f,0,-3,w-1,1.2f);
    } else {
        oval(p,INK,0,0,w,h*open+.5f);
        oval(p,WHITE_EYE,0,0,w-1,(h-1.48f)*open);
        float u = (near ? 1.95f : 1.25f)-1.4f*r.glance;
        float v = (.36f+1.44f*r.glance)*open;
        oval(p,PUPIL,u,v,1.93f+.1f*r.face,3.08f*open);
        oval(p,WHITE_EYE,u-.48f,v-1.5f*open,.65f,.73f*open);
        if (r.face == 2 && open > .8f) {
            float lid = -3.2f*open;
            path(p,r.palette.shade,INK,.93f,0,lid-1,
                 PATH({1-w,lid},{0,-9.6f*open},{w-1,lid},{0,lid+1}));
        }
    }
    float brow = -h*open-1-.55f*r.smile;
    if (near) curve(p,INK,1.12f,-4.8f,brow+.55f,0,brow-2.4f,3,brow-.18f*r.face);
    else curve(p,INK,1.1f,-3.2f,brow-.2f,0,brow-2,3.2f,brow+.9f);
}

static void mouth(Fish r)
{
    Plane p = joint(r.head,r.lip.x,r.lip.y,0,1,1);
    Palette c = r.palette;
    if (r.sip > .12f) {
        // The socket stays at the center of the pucker throughout the gulp.
        path(p,c.light,INK,1.12f,-2,0,PATH({-4.9f,-2.3f},{-1.9f,-2.1f},{-.6f,-3},
             {2.3f,-3.3f},{2.1f,-.2f},{2.1f,3.8f},{-.8f,3},{-4.2f,1.7f}));
        oval(p,INK,0,0,1.24f,1.75f);
        curve(p,c.shade,1.1f,-12,-1,-8,1,-5.7f,.25f);
        return;
    }
    float grin = r.face ? 1.4f+.3f*r.face : .18f;
    float gap = fmaxf(0,(grin+1.9f*r.smile)*(1-1.6f*r.chew)+(4.85f-grin)*r.bite);
    float corner = -14.9f-.6f*r.face;
    float top = -1.65f*r.bite;
    // Let the cheek pull back on a bite and puff out between bites.
    if (gap > .45f) {
        path(p,0x6a2336,INK,1.05f,-5,gap*.49f,
             PATH({corner,-1.7f},{-10,1.2f+top},{-.2f,top-.6f},{2,top-.4f},
                  {1.1f,gap*.48f},{-.8f,2*gap},{-6,gap*1.48f},{-12,gap}));
        if (gap > 1.1f) {
            path(p,WHITE_EYE,0,0,-6,.8f+top,PATH({corner+3.1f,.21f},
                 {-7,1.8f+top},{.4f,top+.05f},{-.3f,top+1.36f},
                 {-4.7f,top+1.74f},{-10.1f,1.6f+top}));
        }
        if (gap > 2.4f) oval(p,0xff7c82,-4.7f,1.08f*gap,2.35f,.23f*gap);
    } else {
        curve(p,INK,1.32f,corner,-1.8f,-9,2.2f,.4f,0);
    }
    curve(p,INK,1.15f,corner-1.1f,-.18f,corner-1.1f,-2.7f,corner+1.8f,-2.06f);
}

static void head(Fish r)
{
    Plane p = r.head;
    Palette c = r.palette;
    float jaw = 35.8f+1.25f*r.bite+r.chew;
    dorsal(r);
    path(p,c.skin,INK,1.45f,26,22,PATH({12.5f,32.7f},{9,24.5f},{11.6f,17},
         {15.9f,3.3f},{29.1f,5.1f},{40,5.1f},{41.3f,17.4f},
         {41.7f,21.8f},{44.7f,25.1f},{47.6f,29.6f},{40.6f,33.4f+r.bite},
         {36.9f,jaw},{30.1f,jaw+.4f},{21.8f,jaw+.8f}));
    path(p,c.shade,0,0,14.4f,24,PATH({13,32.1f},{7.8f,17.6f},{20,8.5f},
         {11.7f,21},{17.6f,33.6f},{14.2f,32.8f}));
    path(p,c.light,0,0,34,30,PATH({21.7f,29.4f},{22.6f,23.2f},{33,24.7f},
         {39,25.9f},{43.8f,25.1f},{47.6f,30.7f},{37.6f,jaw-1.7f},
         {28.9f,jaw+1.1f},{23.2f,jaw-2.2f},{21.5f,32}));
    curve(p,c.light,1.3f,17.2f,12.9f,20.5f,8.5f,25.6f,8.1f);
    curve(p,INK,1.05f,16.3f,24.3f,14.7f,26.8f,17.3f,29.1f);
    curve(p,INK,.94f,18.9f,25.4f,17.7f,27.8f,20.2f,29.7f);
    oval(p,c.shade,18.7f,20,1.8f,1.65f);
    oval(p,c.shade,21.1f,22.6f,1.13f,1.08f);
    if (r.face&2) oval(p,c.shade,19.5f,16.2f,1.05f,1.14f);
    eye(r,false);
    eye(r,true);
    mouth(r);
}

void draw_civilian(Rectangle box, uint32_t appearance, bool left, FishPose pose, float phase, Color tint)
{
    if (!tint.a || box.width <= 0 || box.height <= 0) return;
    Fish r = pose_fish(box,appearance,left,pose,phase,tint);
    rlSetTexture(rlGetTextureIdDefault());
    leg(r,false);
    leg(r,true);
    fin(r,false);
    shirt(r);
    fin(r,true);
    head(r);
    rlSetTexture(0);
}
