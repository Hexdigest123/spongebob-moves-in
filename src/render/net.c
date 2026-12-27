/* HEX-545. Orthographic hoop and gathered net in the moving hand's frame. */
#include "render/net.h"
#include "core/day.h"

#include <math.h>
#include <raymath.h>

static const float radius = 23.5f;
static const Color bark = {76,40,28,255};
static const Color honey = {233,162,69,255};
static const Color glint = {255,233,154,255};

typedef struct {
    Vector2 along, across; // one design pixel along/across the pole
    Vector2 span, depth, trail;
    float squeeze;
} Frame;

static Vector2 offset(Vector2 p, Vector2 axis, float d)
{
    return Vector2Add(p,Vector2Scale(axis,d));
}

static Frame frame(JellyNet n)
{
    Vector2 d = Vector2Subtract(n.rim,n.grip);
    Vector2 x = Vector2Scale(Vector2Normalize(d),n.z);
    Vector2 y = d.x < 0 ? (Vector2){x.y,-x.x} : (Vector2){-x.y,x.x};
    float t = Clamp(n.turn,-1,1);
    float squeeze = sqrtf(1-.8f*t*t);
    // Swing about the pole. Face-on, let the loose end drift out past
    // the crown instead of folding all the threads into the aperture.
    float drift = .81f*(1-t*t);
    Vector2 dir = Vector2Normalize((Vector2){drift,-t});
    Vector2 span = offset(Vector2Scale(x,dir.y),y,-dir.x*squeeze);
    Vector2 depth = offset(Vector2Scale(x,dir.x),y,dir.y*squeeze);
    Vector2 trail = offset(Vector2Scale(x,52*drift),y,-52*t);
    return (Frame){x,y,span,depth,trail,squeeze};
}

bool net_hit(JellyNet n, Vector2 point)
{
    Frame f = frame(n);
    Vector2 d = Vector2Subtract(point,n.rim);
    float x = Vector2DotProduct(d,f.along);
    float y = Vector2DotProduct(d,f.across)/f.squeeze;
    float r = radius*n.z*n.z;
    return x*x+y*y <= r*r;
}

static Vector2 center(JellyNet n, Frame f, float t)
{
    Vector2 p = offset(n.rim,f.trail,t);
    p.y += n.z*8*t*t;
    return p;
}

Vector2 net_pocket(JellyNet n)
{
    // At a shallow tilt the bell is seen through the mouth; once the
    // side is exposed, settle it deeper into the swinging bag.
    Vector2 p = center(n,frame(n),.12f+.42f*n.turn*n.turn);
    p.y -= 3*n.z;
    return p;
}

static void stroke(Vector2 a, Vector2 b, float w, Color c)
{
    DrawLineEx(a,b,w,c);
    DrawCircleV(a,w*.5f,c);
    DrawCircleV(b,w*.5f,c);
}

static Vector2 local(JellyNet n, Frame f, float x, float y)
{
    return offset(offset(n.grip,f.along,x),f.across,y);
}

static void handle(JellyNet n, Frame f)
{
    float z = n.z;
    float end = Vector2Distance(n.grip,n.rim)/z-radius;
    Vector2 butt = local(n,f,-12,0), socket = local(n,f,end,0);
    stroke(butt,socket,6.6f*z,bark);
    stroke(butt,socket,4.6f*z,(Color){162,87,39,255});
    stroke(offset(butt,f.across,-.55f),offset(socket,f.across,-.55f),3.3f*z,honey);
    stroke(local(n,f,-12,-1),local(n,f,end-5,-1),1.1f*z,glint);
    // Raised bamboo nodes and three turns of twine over the socket.
    for (int i = 0; i < 2; ++i) {
        float u = i ? end*.52f : -9;
        stroke(local(n,f,u,-2.5f),local(n,f,u+.45f,2.5f),2.3f*z,bark);
        stroke(local(n,f,u,-2.4f),local(n,f,u+.35f,1.9f),1.2f*z,honey);
    }
    stroke(local(n,f,end-6,0),socket,8*z,bark);
    for (int i = 0; i < 3; ++i) {
        float u = end-7+i*2.35f;
        stroke(local(n,f,u,-2.45f),local(n,f,u+.8f,2.45f),1.9f*z,(Color){204,121,55,255});
        stroke(local(n,f,u,-2.3f),local(n,f,u+.35f,0),1.6f*z,glint);
    }

    bool star = n.who == PATRICK;
    Color ink = star ? (Color){147,54,70,255} : (Color){133,83,10,255};
    Color skin = star ? (Color){255,151,146,255} : (Color){255,231,53,255};
    Color light = star ? (Color){255,198,174,255} : (Color){255,251,146,255};
    if (n.who == KEVIN) {
        ink = (Color){16,75,27,255};
        skin = (Color){87,185,69,255};
        light = (Color){159,225,96,255};
    }
    DrawCircleV(n.grip,(star ? 6.4f : 5.5f)*z,ink);
    DrawCircleV(local(n,f,0,-.4f),(star ? 5.45f : 4.7f)*z,skin);
    for (int i = -1; i <= 1; ++i) {
        float u = i*(star ? 3.7f : 3.2f);
        Vector2 a = local(n,f,u,-3), b = local(n,f,u+.6f,1.6f-i*i*.55f);
        stroke(a,b,(star ? 4.9f : 4.3f)*z,ink);
        stroke(a,b,(star ? 3.4f : 2.9f)*z,skin);
        DrawCircleV(a,.96f*z,light);
    }
    Vector2 thumb = local(n,f,3.8f,3.1f);
    stroke(thumb,n.grip,5*z,ink);
    stroke(thumb,n.grip,3.4f*z,skin);
}

// The hand can mirror, and panels change winding as the bag rolls over.
static void panel(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color tint)
{
    Vector2 u = Vector2Subtract(b,a), v = Vector2Subtract(c,a);
    if (u.x*v.y > u.y*v.x) DrawTriangleStrip((Vector2[]){b,a,d,c},4,tint);
    else DrawTriangleStrip((Vector2[]){a,b,c,d},4,tint);
}

static void rim(JellyNet n, Frame f, float side)
{
    // A round cane section, shaded across the tube and around the bend.
    const Color bands[] = {bark,{145,73,34,255},honey,glint,honey,bark};
    const float widths[] = {-3.25f,-2.25f,-1,0,1.1f,2.25f,3.25f};
    Vector2 edge[2][7];
    for (int i = 0; i <= 32; ++i) {
        float s = side*sinf(i*PI/32), c = cosf(i*PI/32);
        Vector2 radial = offset(Vector2Scale(f.span,c),f.depth,s);
        Vector2 p = offset(n.rim,radial,radius);
        Vector2 tangent = offset(Vector2Scale(f.span,-s),f.depth,c);
        Vector2 normal = Vector2Normalize((Vector2){tangent.y,-tangent.x});
        if (Vector2DotProduct(normal,radial) < 0) normal = Vector2Negate(normal);
        float shadow = .18f*(1+.6f*normal.x+.8f*normal.y);
        Vector2 *a = edge[(i+1)%2], *b = edge[i%2];
        for (int k = 0; k <= 6; ++k) {
            b[k] = offset(p,normal,widths[k]*n.z);
            if (i && k) panel(a[k-1],b[k-1],a[k],b[k],ColorLerp(bands[k-1],bark,shadow));
        }
    }
}

enum { COLS = 12, ROWS = 10 };

static void mesh(JellyNet n, Frame f, bool front)
{
    Vector2 row[2][COLS+1];
    Color fill = front ? (Color){78,222,255,42} : (Color){20,151,222,94};
    Color cord = front ? (Color){245,255,255,221} : (Color){174,241,255,126};
    Color seam = {14,101,154,215};
    for (int i = 0; i <= ROWS; ++i) {
        float t = (float)i/ROWS;
        float r = radius*sqrtf(1-t*t*t);
        Vector2 p = center(n,f,t);
        Vector2 *a = row[(i+1)%2], *b = row[i%2];
        for (int j = 0; j <= COLS; ++j) {
            float angle = j*PI/COLS;
            float bow = radius*(1-t)*(front ? 1 : -1);
            b[j] = offset(offset(p,f.span,r*cosf(angle)),f.depth,bow*sinf(angle));
        }
        if (!i) continue;
        for (int j = 0; j < COLS; ++j) {
            panel(a[j],b[j],a[j+1],b[j+1],fill);
            // Alternating diagonals meet four to a knot on the next ring.
            int odd = (i+j)&1;
            Vector2 from = a[j+odd], to = b[j+1-odd];
            if (front) DrawLineEx(from,to,1.65f*n.z,(Color){8,107,164,103});
            DrawLineEx(from,to,(front ? .98f : .8f)*n.z,cord);
            if (front && odd && i < ROWS) DrawCircleV(to,1.04f*n.z,cord);
        }
        if (front) {
            DrawLineEx(a[0],b[0],1.65f*n.z,seam);
            DrawLineEx(a[COLS],b[COLS],1.65f*n.z,seam);
        }
    }
    if (front) {
        Vector2 tip = center(n,f,1);
        Vector2 end = offset(tip,Vector2Normalize(f.trail),4*n.z);
        end.y += 2*n.z;
        stroke(tip,end,3*n.z,seam);
        stroke(tip,end,1.35f*n.z,cord);
        DrawCircleV(tip,2.6f*n.z,seam);
        DrawCircleV(tip,1.6f*n.z,cord);
    }
}

void net_back(JellyNet n)
{
    Frame f = frame(n);
    mesh(n,f,false);
    handle(n,f);
    rim(n,f,-1);
}

void net_front(JellyNet n)
{
    Frame f = frame(n);
    mesh(n,f,true);
    rim(n,f,1);
}

// The hoop levels out against Squidward's shoulders even when Patrick
// is further up the street. Join the pole to the tilted hoop's socket.
void net_snag(JellyNet n, float caught, bool front)
{
    JellyNet bag = n;
    bag.grip.y += (n.rim.y-n.grip.y)*caught;
    Frame f = frame(bag);
    mesh(bag,f,front);
    if (!front) {
        Vector2 socket = offset(n.rim,f.along,-radius);
        Vector2 shaft = Vector2Normalize(Vector2Subtract(socket,n.grip));
        n.rim = offset(socket,shaft,radius*n.z);
        handle(n,frame(n));
    }
    rim(bag,f,front ? 1 : -1);
}
