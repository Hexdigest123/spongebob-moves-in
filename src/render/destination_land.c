/* Destination scenery, in projected pixels relative to the centre of the lot. */
#include "game.h"

#include <math.h>
#include <rlgl.h>
#include <stdlib.h>

static const Color island_sky = {0,136,215,255}, meadow_sky = {8,118,206,255};
static const Color deep_water = {9,85,173,255};

static void oval(float x, float y, float w, float h, Color c)
{
    DrawEllipseV((Vector2){x,y},w,h,c);
}

static void prop(const Art *art, Kind kind, float x, float y, float h)
{
    Texture2D t = art->objects[kind];
    if (!t.height) return;
    float w = h*t.width/t.height;
    oval(x,y-3,w*.42f,w*.07f,(Color){55,52,79,56});
    DrawTexturePro(t,(Rectangle){0,0,t.width,t.height},
                   (Rectangle){x-w/2,y-h,w,h},(Vector2){0},0,WHITE);
}

// Separate from simulation RNG. Every brush mark has a permanent position.
static float noise(unsigned i)
{
    i = (i ^ (i >> 16))*0x7feb352du;
    i = (i ^ (i >> 15))*0x846ca68bu;
    return (i >> 8)/16777216.f;
}

// Repeat the original scatter in world space. Keep the central pattern
// stationary while the camera reveals more of the next strip on either side.
static float first_strip(float left, float width)
{
    return floorf(left/width+.5f)*width;
}

static void sky_bloom(float x, float y, float r, float turn, Color c)
{
    Vector2 last = {0};
    for (int i = 0; i <= 120; ++i) {
        float a = i*PI/60;
        float d = r*(.67f+.28f*cosf(5*a+.28f*sinf(3*a))+.07f*sinf(2*a));
        Vector2 p = {x+d*cosf(a+turn), y+.78f*d*sinf(a+turn)};
        if (i) DrawLineEx(last,p,.061f*r,c);
        last = p;
    }
    DrawRing((Vector2){x,y},.09f*r,.15f*r,0,360,24,c);
}

static void hills(float left, float right)
{
    for (int i = (int)floorf((left-198)/183); 183*i <= right+198; ++i) {
        float x = 183*i, h = 88+57*sinf(i*2.7f);
        oval(x,-107,198,h,(Color){59,177,177,255});
    }
    for (int i = (int)floorf((left-300)/241); 241*i <= right+218; ++i) {
        float x = 241*i+47, h = 90+36*cosf(i*2);
        oval(x,-110,218,h+4,(Color){38,161,136,255});
        oval(x,-110,218,h,(Color){211,246,117,255});
        oval(x+14,-93,216,h+9,(Color){127,212,98,255});
        oval(x+54,-82,192,h,(Color){69,189,129,255});
        for (int j = 0; j < 27; ++j) {
            float dx = noise(j+98*i)*300-150;
            float y = -110-h*sqrtf(1-dx*dx/(218*218))+8+noise(j+45)*38;
            oval(x+dx,y,2+j%5,2,(Color){243,255,140,165});
        }
    }
}

static void backdrop(float t, float pan, Rectangle area)
{
    int left = (int)floorf(area.x)-1, width = (int)ceilf(area.width)+3;
    float right = left+width;
    DrawRectangleGradientV(left,-464,width,340,island_sky,(Color){165,255,223,255});
    rlPushMatrix();
    rlTranslatef(pan,0,0);
    for (int i = (int)floorf((left-pan-240)/220); 220*i <= right-pan+200; ++i) {
        float x = 220*i+21*sinf(i+.24f*t);
        DrawTriangle((Vector2){x+128,-464},(Vector2){x-171,-150},
                     (Vector2){x+208,-464},(Color){243,255,245,30});
    }
    sky_bloom(-386,-260,92,.43f,(Color){200,255,174,157});
    sky_bloom(-95,-310,58,.1f,(Color){100,241,255,165});
    sky_bloom(309,-258,110,-.5f,(Color){248,205,255,148});
    sky_bloom(562,-321,48,.25f,(Color){240,254,152,149});
    sky_bloom(-708,-234,67,.7f,(Color){77,148,212,135});
    sky_bloom(809,-208,88,0,(Color){239,255,168,130});
    hills(left-pan,right-pan);
    rlPopMatrix();

    int horizon = -128;
    Color sea = {40,148,207,255};
    DrawRectangleGradientV(left,horizon,width,350,(Color){85,235,222,255},sea);
    DrawRectangleGradientV(left,horizon+350,width,800,sea,(Color){27,85,169,255});
    DrawRectangle(left,horizon,width,3,(Color){214,255,251,204});
    for (float dx = first_strip(left-36,2600); dx < right+36+1300; dx += 2600) {
        for (int i = 0; i < 710; ++i) {
            float x = dx+noise(i+132)*2600-1300+6*sinf(t+i);
            float y = horizon+5+noise(i+998)*890;
            if (x < left-30 || x > right+30 || y < area.y-8 || y > area.y+area.height+8) continue;
            float flash = .5f+.5f*sinf(i+t*2);
            oval(x,y,3+noise(i+51)*26,1+flash,(Color){177,255,252,48+81*flash});
            if (i%7 == 0) {
                oval(x,y,1,7*flash,WHITE);
                oval(x,y,9*flash,1,WHITE);
            }
        }
    }
}

typedef struct { Vector2 p; Color c; } Stop;

static void vertex(Stop v)
{
    rlColor4ub(v.c.r,v.c.g,v.c.b,v.c.a);
    rlVertex2f(v.p.x,v.p.y);
}

static Color sand(float x, float y)
{
    float across = y+.13f*x+20*sinf(x*.011f+y*.009f);
    float light = .5f+.26f*sinf(.042f*across)+.15f*cosf(.017f*x-.019f*y)
                        +.09f*sinf(.09f*across);
    return ColorLerp((Color){248,186,98,255},(Color){255,235,164,255},light);
}

// Tapered strokes following the wind on the grass or the current on sand.
static void sweep(float x, float y, float length, float size, Color tint)
{
    Vector2 last = {x,y}, edge = last;
    for (int i = 1; i <= 24; ++i) {
        float u = i/24.f;
        Vector2 p = {x+length*u,y-18*u+size*sinf(u*5)};
        Vector2 q = {p.x,p.y+size*sinf(u*PI)};
        DrawTriangle(last,edge,p,tint);
        DrawTriangle(edge,q,p,tint);
        last = p;
        edge = q;
    }
}

// The playable ridge follows the back of the 26-cell diamond, with a
// rounded summit and two saddles opening onto the hills behind it.
static float crest(float x)
{
    float u = sqrtf(x*x+6400), shoulder = (u-558)/108;
    return -470 + fminf(325,.48f*u) + 10*sinf(.015f*x) - 6*sinf(.024f*x)
           - 42*expf(-shoulder*shoulder) - 22*expf(-x*x/130000);
}

static void connect(const Stop *left, const Stop *right, int count)
{
    for (int j = 1; j < count; ++j) {
        vertex(left[j-1]); vertex(left[j]); vertex(right[j]); vertex(right[j-1]);
    }
}

static void field_sky(float t, float pan, Rectangle area)
{
    int left = (int)floorf(area.x)-1, width = (int)ceilf(area.width)+3;
    DrawRectangleGradientV(left,-645,width,540,meadow_sky,(Color){110,248,232,255});
    rlPushMatrix();
    rlTranslatef(pan*.42f,0,0);
    float start = left-pan*.42f;
    // Continue the rays along their original edges above the old sky.
    float top = fminf(-840,area.y-1), extra = (-840-top)/710;
    for (int i = (int)floorf((start-300-540*extra)/225); 225*i <= start+width+320; ++i) {
        float x = 225*i+35*sinf(i+.24f*t);
        DrawTriangle((Vector2){x+128+408*extra,top},(Vector2){x-280,-130},
                     (Vector2){x+260+540*extra,top},(Color){213,255,255,19});
        sky_bloom(226*i+31,-570+103*sinf(2*i+1),69+27*cosf(i),i*.5f,
                  i%2 ? (Color){182,251,162,136} : (Color){88,226,255,155});
    }
    sky_bloom(-410,-323,56,.36f,(Color){246,255,148,185});
    sky_bloom(380,-317,66,-.42f,(Color){254,203,255,171});
    sky_bloom(-896,-382,94,.85f,(Color){129,236,255,191});
    sky_bloom(902,-315,57,.2f,(Color){253,255,154,158});
    rlPopMatrix();
}

// A winding ribbon widens into sunny glades. Use its edges for the
// grass and pebble scatter too, so no stems sprout through the trail.
static float trail(float x, float *width)
{
    float a = (x+248)/112, b = (x-175)/96;
    *width = 13+4*sinf(.023f*x)+33*expf(-a*a)+31*expf(-b*b)+2*sinf(.067f*x);
    // Level off the slope on the far right so the trail stays below the crest.
    return 32-89*sinf(.0069f*x)+22*sinf(.016f*x)-.043f*fminf(x,1600);
}

static Color turf(float x, float y)
{
    float v = y+42*sinf(.008f*x+.004f*y)+14*sinf(.017f*x-.012f*y);
    float light = .53f+.26f*cosf(.024f*v)+.14f*sinf(.017f*x-.014f*y)+.07f*sinf(.08f*v);
    return ColorLerp((Color){51,171,99,255},(Color){225,246,87,255},light);
}

static void field_slopes(float left, float right, float bottom)
{
    // From the highest crest (-454) to the lowest visible point at 4:3
    // (368 + 480/.625), plus one row for interpolation at the bottom.
    enum { ROWS = 80 };
    int rows = (int)fminf(ROWS,ceilf((bottom+454)/20));
    Stop strips[2][10+ROWS+1];
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    for (int i = 0; i*8 <= right-left+8; ++i) {
        float x = left+i*8, y = crest(x);
        float far = -230+26*cosf(.013f*x)+16*sinf(.027f*x);
        float near = -184+26*sinf(.015f*x)+7*cosf(.03f*x);
        Stop *cur = strips[i%2], *old = strips[1-i%2];
        int n = 0;
        cur[n++] = (Stop){{x,far},{43,178,188,255}};
        cur[n++] = (Stop){{x,far+65},{82,224,193,255}};
        cur[n++] = (Stop){{x,-100},{82,224,193,255}};
        if (i) connect(old,cur,n);
        cur += n;
        old += n;
        n = 0;
        cur[n++] = (Stop){{x,near},{208,250,114,255}};
        cur[n++] = (Stop){{x,near+5},{148,225,101,255}};
        cur[n++] = (Stop){{x,near+59},{31,165,123,255}};
        cur[n++] = (Stop){{x,-85},{31,165,123,255}};
        if (i) connect(old,cur,n);
        cur += n;
        old += n;
        n = 0;
        cur[n++] = (Stop){{x,y},{64,154,98,255}};
        cur[n++] = (Stop){{x,y+2},{246,255,142,255}};
        cur[n++] = (Stop){{x,y+9},{209,245,80,255}};
        for (int j = 0; j <= rows; ++j) {
            float h = y+23+20*j;
            cur[n++] = (Stop){{x,h},turf(x,h)};
        }
        if (i) connect(old,cur,n);
    }
    rlEnd();
    rlSetTexture(0);
}

static void field_trail(float left, float right)
{
    Stop strips[2][8];
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    for (int i = 0; i*5 <= right-left+5; ++i) {
        float x = left+i*5, w, y = trail(x,&w);
        float top = y-w+2*sinf(.098f*x), bottom = y+w+3*cosf(.082f*x);
        Stop *cur = strips[i%2];
        cur[0] = (Stop){{x,top-12},{227,252,95,0}};
        cur[1] = (Stop){{x,top-2},{224,245,88,233}};
        cur[2] = (Stop){{x,top},{128,172,54,255}};
        cur[3] = (Stop){{x,top+3},{236,170,75,255}};
        cur[4] = (Stop){{x,y},{255,233,152,255}};
        cur[5] = (Stop){{x,bottom},{248,201,97,255}};
        cur[6] = (Stop){{x,bottom+3},{230,250,93,255}};
        cur[7] = (Stop){{x,bottom+15},{208,241,78,0}};
        if (i) connect(strips[1-i%2],cur,8);
    }
    rlEnd();
    rlSetTexture(0);
}

// Eight edges suffice for small flecks and petals even at 2x.
static void fleck(float x, float y, float w, float h, Color c)
{
    float a = w*.71f, b = h*.71f;
    Vector2 p[] = {{x-w,y},{x-a,y+b},{x,y+h},{x+a,y+b},
                   {x+w,y},{x+a,y-b},{x,y-h},{x-a,y-b}};
    DrawTriangleFan(p,8,c);
}

static void blades(float x, float y, float size, float time)
{
    float sway = .19f*sinf(time*1.7f+x*.014f+y*.036f);
    fleck(x,y,size*.52f,size*.11f,(Color){25,118,69,76});
    for (int i = -2; i <= 2; ++i) {
        float h = size*(.98f-.24f*abs(i)+.12f*sinf(x+i));
        Vector2 a = {x+i*size*.084f,y}, b = {a.x+size*.12f,y};
        for (int j = 1; j <= 5; ++j) {
            float u = j*.2f;
            Vector2 end = {x+h*(u*(i*.45f+u*sway)+.11f*sinf(u*6+i)),y-h*u};
            Vector2 edge = {end.x+size*(1-u)*.25f,end.y};
            DrawTriangle(a,b,end,(Color){33,147,84,255});
            DrawTriangle(b,edge,end,(Color){76,181,64,255});
            a = end;
            b = edge;
        }
    }
}

static void daisies(float x, float y, int seed, float time)
{
    for (int k = 0; k < 3+seed%5; ++k) {
        float dx = x+noise(seed*71+k)*57-29, dy = y+noise(seed*39+k)*18;
        float r = 1.6f+noise(seed*17+k)*1.8f;
        Vector2 head = {dx+1.6f*sinf(time*1.7f+dx*.014f+dy*.036f),dy-3*r};
        fleck(dx,dy,2*r,.62f*r,(Color){30,133,67,86});
        DrawLineEx((Vector2){dx,dy},head,1.4f,(Color){57,144,65,255});
        for (int j = 0; j < 5; ++j) {
            float a = j*2*PI/5+k;
            fleck(head.x+r*1.3f*cosf(a),head.y+r*sinf(a),r,.85f*r,
                 seed%5 ? (Color){255,255,230,255} : (Color){255,176,205,255});
        }
        fleck(head.x,head.y,r,r*.82f,(Color){255,162,28,255});
    }
}

static void meadow_strokes(Rectangle area, float dx, float dy)
{
    for (int i = 0; i < 515; ++i) {
        float x = noise(135+i)*3200-1600+dx, y = noise(2914+i)*1200-380+dy;
        if (x < area.x-200 || x > area.x+area.width || y < area.y-36 || y > area.y+area.height+36 ||
            y < fmaxf(crest(x),crest(x+155))+38) continue;
        sweep(x,y,49+noise(i)*114,3+noise(i+821)*10,
              i%3 ? (Color){255,255,144,56} : (Color){23,139,92,42});
    }
}

static void trail_pebbles(Rectangle area, float dx)
{
    for (int i = 0; i < 690; ++i) {
        float x = noise(i+225)*3200-1600+dx;
        if (x < area.x-12 || x > area.x+area.width+12) continue;
        float w, y = trail(x,&w);
        y += (i%2 ? 1 : -1)*(w-4-noise(i+914)*w*.7f);
        if (y < area.y-5 || y > area.y+area.height+5) continue;
        float r = 1+noise(i+57)*3;
        fleck(x,y,r,.55f*r,(Color){199,121,58,139});
        fleck(x-1,y-1,r*.86f,r*.44f,(Color){255,248,184,211});
        fleck(x+5,y+2,1.3f,.9f,(Color){179,101,44,124});
    }
}

static void meadow_detail(Rectangle area, float time, float dx, float dy)
{
    for (int i = 0; i < 8650; ++i) {
        float x = noise(i+41)*3200-1600+dx, y = noise(i+9384)*1260-430+dy;
        if (x < area.x-40 || x > area.x+area.width+40 || y < area.y-45 ||
            y > area.y+area.height+45 || y < crest(x)+6) continue;
        float w, path = trail(x,&w);
        float d = fabsf(y-path)-w;
        Color c = i%3 ? (Color){255,255,180,158} :
                  d < 0 ? (Color){188,102,47,114} : (Color){25,138,76,108};
        fleck(x,y,1+noise(i)*3,.7f+noise(i+7),c);
        if (!(i%4)) fleck(x+6,y-2,1.4f,.9f,c);
        if (d < 7) continue;
        if (!(i%11)) blades(x,y,9+noise(i+111)*20,time);
        if (!(i%54) && d > 30) daisies(x,y,i,time);
    }
}

static void meadow(const Art *art, float time, float cx, Rectangle area)
{
    // Both meshes sample a fixed lattice (8 and 5 pixels respectively).
    float left = floorf(area.x/40)*40, right = area.x+area.width, bottom = area.y+area.height;
    field_sky(time,cx,area);
    field_slopes(left,right,bottom);
    for (float dx = first_strip(left-200,3200); dx < right+1600; dx += 3200) {
        meadow_strokes(area,dx,0);
        if (bottom+36 > 820) meadow_strokes(area,dx,1200);
    }
    field_trail(left,right);
    for (float dx = first_strip(left-40,3200); dx < right+40+1600; dx += 3200) {
        trail_pebbles(area,dx);
        meadow_detail(area,time,dx,0);
        if (bottom+45 > 830) meadow_detail(area,time,dx,1260);
    }

    // Keep landmarks beyond |x| + 2|y| = 832, framing the open valley.
    static const struct { Kind kind; int x,y,h; } rocks[] = {
        {BLUE_SPIRE,-136,-389,100},{TEAL_WEED,-108,-381,30},
        {KELP_ROCK,167,-367,67},{FLOWERS,132,-367,29},
        {BLUE_SPIRE,-457,-233,110},{REEF,-542,-197,162},
        {FAN_CORAL,-619,-175,91},{FLOWERS,-475,-197,38},
        {TALL_KELP,591,-179,164},{REEF_ARCH,501,-208,138},
        {PINK_CORAL,557,-168,82},{AQUA_WEED,437,-214,38},
        {BLUE_CORAL,-872,-58,113},{KELP_ROCK,-817,-39,76},
        {ORANGE_CORAL,942,-3,183},{BLOOM_ROCK,898,21,89},
        {FOREST_KELP,-712,268,166},{CORAL,-660,245,114},
        {TALL_KELP,-563,368,172},{BLOOM_ROCK,-499,338,111},
        {TEAL_WEED,-424,302,47},{PINK_CORAL,-595,365,136},
        {ORANGE_CORAL,587,369,192},{BLUE_WEED,515,318,74},
        {CORAL,463,353,98},{FLOWERS,401,328,44},{FAN_CORAL,725,238,119},
        {REEF_ARCH,-751,578,184},{AQUA_WEED,-657,593,73},
        {KELP_ROCK,-298,466,114},{FLOWERS,-234,455,39},
        {FOREST_KELP,142,636,229},{PINK_CORAL,76,615,117},
        {BLUE_SPIRE,359,528,152},{CLAM,427,483,74},
        {REEF,768,607,206},{OLIVE_CORAL,662,577,117}
    };
    for (unsigned i = 0; i < sizeof rocks/sizeof *rocks; ++i)
        prop(art,rocks[i].kind,rocks[i].x,rocks[i].y,rocks[i].h);
}

static void pier(const Art *art)
{
    const Color wood = {126,67,61,255};
    rlPushMatrix();
    rlTranslatef(-45,-65,0);
    for (int i = 18; i >= 0; --i) {
        float x = 337+12*i, y = -90-5*i;
        if (i%4 == 2 && i > 2) {
            oval(x+26,y+43,31,5,(Color){10,122,158,143});
            DrawRectangle(x+17,y,14,43,wood);
            DrawRectangle(x+19,y,4,43,(Color){197,107,53,255});
        }
        Vector2 a = {x-32,y-15}, b = {x+32,y+15};
        DrawLineEx((Vector2){x-32,y-7},(Vector2){x+32,y+23},15,wood);
        DrawLineEx(a,b,15,wood);
        DrawLineEx(a,b,12,i%3 ? (Color){241,162,79,255} : (Color){255,190,103,255});
        DrawLineEx((Vector2){x-33,y-18},(Vector2){x+31,y+12},2,(Color){255,223,147,255});
    }
    for (int i = 0; i < 5; ++i) {
        float x = 368+48*i, y = -78-20*i;
        DrawRectangle(x-5,y-22,10,30,wood);
        DrawRectangle(x-3,y-20,3,23,(Color){245,152,74,255});
        oval(x,y-22,6,3,(Color){255,210,131,255});
        if (i) DrawSplineSegmentBezierQuadratic((Vector2){x-48,y+4},
                (Vector2){x-24,y+12},(Vector2){x,y-16},3,(Color){255,249,202,255});
    }
    rlPopMatrix();
    prop(art,LIFEGUARD_TOWER,442,-67,113);
}

static void starfish(float x, float y, float size)
{
    oval(x+2,y+2,size*.83f,size*.48f,(Color){194,104,61,97});
    for (int i = 0; i < 5; ++i) {
        float a = 2*PI*i/5+.33f;
        Vector2 end = {x+size*cosf(a),y+size*.7f*sinf(a)};
        Vector2 left = {x-size*.31f*sinf(a),y+size*.22f*cosf(a)};
        Vector2 right = {2*x-left.x,2*y-left.y};
        DrawTriangle(left,end,right,(Color){229,90,54,255});
        DrawTriangle((Vector2){x,y},end,right,(Color){255,144,74,255});
        oval((x+end.x)/2,(y+end.y)/2,1.3f,1, (Color){255,231,145,255});
    }
}

// The far edge of the lot is y = -224 + |x|/2. Keep even the highest
// wash beyond it. Sand continues past the other three edges of the camera.
static float shore(float x)
{
    float u = fminf(640,fmaxf(-640,x));
    return -247 + .16f*(sqrtf(u*u+8100)-90) - .069f*u + 10*sinf(.015f*x) - 5*sinf(.033f*x);
}

static float swash(float x, float time)
{
    return 7*sinf(time*1.35f+.013f*x) + 4*cosf(.047f*x-time) -
           3*fabsf(sinf(.089f*x+.75f*sinf(.03f*x+time)));
}

static void shoreline(float t, Rectangle area)
{
    // Sample one continuous coast from left to right. Only the surf bands
    // move; the sand grain and the wet-sand line stay locked to the world.
    enum { SAND_ROWS = 38 };
    int rows = (int)fminf(SAND_ROWS,ceilf((area.y+area.height+249)/31));
    float left = floorf(area.x/6)*6, right = area.x+area.width;
    Stop strip[2][SAND_ROWS+14];
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    for (int i = 0; 6*i <= right-left+6; ++i) {
        float x = left+6*i, bank_y = shore(x), edge = bank_y+swash(x,t);
        float breaker = edge-43-7*sinf(t+.023f*x);
        Stop *cur = strip[i%2], *old = strip[1-i%2];
        int n = 0;
        cur[n++] = (Stop){{x,-720},deep_water};
        cur[n++] = (Stop){{x,bank_y-212},{13,139,207,255}};
        cur[n++] = (Stop){{x,bank_y-111},{13,189,211,255}};
        cur[n++] = (Stop){{x,breaker-7},{43,214,220,255}};
        cur[n++] = (Stop){{x,breaker-2},{176,250,236,255}};
        cur[n++] = (Stop){{x,breaker},{206,255,247,255}};
        cur[n++] = (Stop){{x,breaker+3},{47,206,206,255}};
        cur[n++] = (Stop){{x,edge-15},{96,236,216,255}};
        cur[n++] = (Stop){{x,edge-5-4*sinf(.072f*x+t)},{181,252,226,255}};
        cur[n++] = (Stop){{x,edge-2},{255,255,243,255}};
        cur[n++] = (Stop){{x,edge+3},{255,255,247,255}};
        cur[n++] = (Stop){{x,edge+5},{249,208,130,255}};
        cur[n++] = (Stop){{x,bank_y+22},{239,173,86,255}};
        for (int j = 0; j <= rows; ++j) {
            float y = bank_y+25+31*j;
            cur[n++] = (Stop){{x,y},sand(x,y)};
        }
        if (i) connect(old,cur,n);
    }
    rlEnd();
    rlSetTexture(0);
}

static void surf_glints(Rectangle area, float t, float dx)
{
    for (int i = 0; i < 830; ++i) {
        float x = noise(i+18)*2380-1190+dx+4*sinf(i+t);
        if (x < area.x-28 || x > area.x+area.width+28) continue;
        float w = noise(i+471), y = shore(x);
        float flash = .5f+.5f*sinf(2*t+i);
        if (i%2) {
            y -= 25+540*w;
            oval(x,y,4+noise(i+618)*23,.8f+flash,(Color){181,255,255,50+92*flash});
            if (i%9 == 1) {
                oval(x,y,1,7*flash,WHITE);
                oval(x,y,10*flash,1,WHITE);
            }
        } else {
            y += swash(x,t)-5-w*w*29;
            oval(x,y,1+flash*3,1+flash,(Color){246,255,236,219});
        }
    }
}

static void beach_marks(Rectangle area, float dx, float dy)
{
    for (int i = 0; i < 2350; ++i) {
        float x = noise(i+673)*2390-1195+dx, y = noise(i+78)*890-220+dy;
        if (x < area.x-8 || x > area.x+area.width+160 || y < area.y-32 ||
            y > area.y+area.height+32 || y < shore(x)+27) continue;
        Color c = i%3 ? (Color){255,255,207,158} : (Color){193,108,53,97};
        oval(x,y,1+noise(i)*3,.7f+noise(i+7),c);
        if (!(i%5)) oval(x-6,y+3,1.3f,.9f,c);
        if (!(i%21) && y > shore(x)+95)
            sweep(x,y,-44-115*noise(i+15),4+noise(i)*7,(Color){255,251,177,70});
    }
}

static void towel(float x, float y, float angle, Color stripe)
{
    rlPushMatrix();
    rlTranslatef(x,y,0);
    rlScalef(1,.52f,1);
    rlRotatef(angle,0,0,1);
    DrawRectangle(-51,-25,106,58,(Color){143,62,47,83});
    DrawRectangle(-53,-29,106,58,(Color){255,252,223,255});
    for (int i = -2; i <= 2; ++i) DrawRectangle(20*i-5,-29,10,58,stripe);
    for (int side = -1; side <= 1; side += 2)
        for (int i = -25; i <= 25; i+=5)
            DrawLineEx((Vector2){53*side,i},(Vector2){58*side,i+1},2,WHITE);
    rlPopMatrix();
}

// Local beachgoers have no town slots, timers or pick targets. The water
// cuts across the moving body, with a second, tinted slice below the surface.
// They give up their lanes once they live in town.
static void bathers(const Art *art, float t, const FirstDay *d)
{
    static const struct { float x, reach, period, depth, width; } lanes[] = {
        {-403,62,24,54,49}, {-213,73,30,34,51}, {147,78,36,46,47}
    };
    static const int swimmers[] = {SOPHIE,TYLER,MARTHA};
    for (int i = 0; i < 3; ++i) {
        if (day_present(d,swimmers[i])) continue;
        float lap = t*2*PI/lanes[i].period+2*i;
        float stroke = t*2*PI/(2+i*.5f)+i;
        float dir = cosf(lap) < 0 ? -1 : 1;
        float x = lanes[i].x+lanes[i].reach*sinf(lap);
        float y = shore(x)-lanes[i].depth+6*sinf(lap*2)+1.5f*sinf(stroke);
        float w = lanes[i].width, h = 62, top = 28+2.5f*cosf(stroke);
        Texture2D body = art->bathers[i];
        oval(x,y+2,w*.68f,6,(Color){6,114,151,108});
        for (int k = 0; k < 3; ++k) {
            float age = fmodf(stroke/(2*PI)+k/3.f,1);
            float wake = x-dir*age*32*fabsf(cosf(lap));
            DrawEllipseLinesV((Vector2){wake,y},w*(.43f+age*.42f),4+age*6,
                              ColorAlpha(WHITE,(1-age)*.85f));
        }
        float v = body.height*top/h;
        DrawTexturePro(body,(Rectangle){0,v,dir*body.width,body.height*9/h},
                       (Rectangle){x-w/2,y,w,9},(Vector2){0},0,(Color){90,212,230,99});
        DrawTexturePro(body,(Rectangle){0,0,dir*body.width,v},
                       (Rectangle){x-w/2,y-top,w,top},(Vector2){0},0,WHITE);
        oval(x,y,w*.46f,1.9f,(Color){147,251,242,235});
        oval(x+dir*w*.22f,y-1,w*.25f,1,WHITE);
    }
}

static void beach(const Art *art, float t, Rectangle area, const FirstDay *d)
{
    shoreline(t,area);
    float right = area.x+area.width;
    for (float dx = first_strip(area.x-32,2380); dx < right+32+1190; dx += 2380)
        surf_glints(area,t,dx);
    for (float dx = first_strip(area.x-8,2390); dx < right+160+1195; dx += 2390) {
        beach_marks(area,dx,0);
        if (area.y+area.height+32 > 670) beach_marks(area,dx,890);
    }
    bathers(art,t,d);
    pier(art);
    towel(-438,-61,-32,(Color){238,89,80,255});
    prop(art,BEACH_UMBRELLA,-411,-74,110);
    prop(art,BEACH_UMBRELLA,-521,-32,83);
    prop(art,SHELL,-388,-43,18);
    towel(-486,232,27,(Color){26,172,184,255});
    prop(art,BEACH_UMBRELLA,-522,217,161);
    prop(art,DRIFTWOOD,-401,241,47);
    prop(art,SHELL,-454,253,22);
    starfish(-352,264,19);
    towel(491,142,-38,(Color){238,89,80,255});
    prop(art,BEACH_UMBRELLA,534,129,118);
    prop(art,CLAM,389,190,68);
    prop(art,AQUA_WEED,433,205,69);
    starfish(489,186,20);
    starfish(511,169,12);
    starfish(-327,80,11);
    starfish(279,112,14);
    starfish(305,106,8);
    for (int i = 0; i < 6; ++i) {
        float x = -763+i*290, y = 365+33*sinf(i*4);
        prop(art,i%2 ? SHELL : DRIFTWOOD,x,y,18+noise(47+i)*19);
        starfish(x+34,y-16,14+5*noise(i+17));
    }
}

// Soundings down the middle of the two painted banks, in 60 px steps.
// The current and canoe share this curve, including the turns at the mouths.
float ticki_channel(float x)
{
    static const float y[] = {82,88,96,98,93,76,45,11,-7,-17,-18,-8,12,41,70,83,82,82,85,91,93};
    float u = fmaxf(0,fminf(20,x/60+10));
    int i = (int)u;
    if (i == 20) return y[i];
    float t = u-i;
    float a = (y[i+1]-y[i ? i-1 : 0])*.5f;
    float b = (y[i < 19 ? i+2 : 20]-y[i])*.5f;
    return y[i]+(y[i+1]-y[i])*t*t*(3-2*t)+t*(1-t)*(a*(1-t)-b*t);
}

static void current(float time)
{
    for (int i = 0; i < 85; ++i) {
        float u = fmodf(noise(i+974)*1140+time*(13+noise(i)*8),1140);
        float x = u-570, y = ticki_channel(x)+noise(i+75)*62-31;
        float fade = fminf(1,fminf(u,1140-u)/80);
        float light = .65f+.35f*sinf(i+time*2.7f);
        oval(x,y,4+noise(i+113)*24,1.35f,ColorAlpha((Color){154,255,243,255},light*fade*.75f));
        if (i%7 == 0) {
            oval(x,y,1,6*light,ColorAlpha(WHITE,fade*light));
            oval(x,y,7*light,1,ColorAlpha(WHITE,fade*light));
        }
    }
}

void draw_destination_land(const Game *g, const Art *art, int map, TownCamera camera)
{
    float time = ((float)(g->clock.ticks % (SIM_HZ*3600))+g->clock.remainder)/SIM_HZ;
    float z = zoom_scale(camera.zoom);
    float center = map == MEADOW ? 12.5f : 6.5f;
    Vector2 origin = cell_screen(camera,center,center);
    Rectangle view = view_bounds();
    // Work in the same lot-relative coordinates as the painted landmarks.
    // The solid sky/deep water continues past the top of each gradient.
    Rectangle area = {(view.x-origin.x)/z,(view.y-origin.y)/z,view.width/z,view.height/z};
    Color background = map == MEADOW ? meadow_sky : map == LAGOON ? deep_water : island_sky;
    DrawRectangleRec(view,background);
    rlPushMatrix();
    rlTranslatef(origin.x,origin.y,0);
    rlScalef(z,z,1);
    if (map == TICKI) {
        backdrop(time,camera.center.x*.52f,area);
        current(time);
        Texture2D shore = art->ticki_shore;
        DrawTexturePro(shore,(Rectangle){0,0,shore.width,shore.height},
                       (Rectangle){-800,-420,1600,840},(Vector2){0},0,WHITE);
        Texture2D grove = art->grove;
        DrawTexturePro(grove,(Rectangle){0,0,grove.width,grove.height},
                       (Rectangle){-102,56,204,102},(Vector2){0},0,WHITE);
    } else if (map == LAGOON) beach(art,time,area,&g->day);
    else meadow(art,time,camera.center.x,area);
    rlPopMatrix();
}
