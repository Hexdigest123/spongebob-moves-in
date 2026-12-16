/* Larry's life preserver. The top loop is pulled taut in the claw.
 * The float swings below it in the actor's depth buffer. */
#include "render/art.h"

#include <math.h>
#include <rlgl.h>
#include <stdlib.h>

enum { SECTIONS = 80, SIDES = 16 };
typedef struct { Vector3 p, normal; } Vertex;
typedef struct { Vector3 grip; float scale, cy, sy, cp, sp, facing; } Frame;

bool patrol_left(float seconds)
{
    return sinf(seconds*.98f) < .54f;
}

static Vector3 rotate(Frame f, float x, float y, float z)
{
    float depth = f.sp*y+f.cp*z;
    return (Vector3){f.cy*x-f.sy*depth,f.cp*y-f.sp*z,f.sy*x+f.cy*depth};
}

// Each quarter has a raised red binding over the white float and grab
// line. Between bindings the line bows out to make four loose handles.
static void section(Vertex *row, Frame f, int i, bool rope)
{
    float angle = 2*PI*i/SECTIONS;
    float x = cosf(angle), y = sinf(angle);
    float gap = fmaxf(0,(abs(i%(SECTIONS/4)-10)-3)/7.f);
    float radius = rope ? 19.2f+4.2f*gap*(2-gap) : 14.2f;
    float tube = rope ? 1.25f : gap == 0 ? 6.2f : 5.7f;
    float lift = rope && i >= 13 && i <= 27 ? 10*gap : 0;
    int sides = rope ? SIDES/2 : SIDES;
    for (int j = 0; j < sides; ++j) {
        float u = cosf(2*PI*j/sides), v = sinf(2*PI*j/sides);
        Vector3 p = rotate(f,(radius+tube*u)*x,(radius+tube*u)*y+lift-33.4f,tube*v);
        row[j].p = (Vector3){f.grip.x+f.scale*p.x,f.grip.y-f.scale*p.y,
                             f.grip.z+.003f*(p.z-7)};
        row[j].normal = rotate(f,u*x,u*y,v);
        // The entire actor cell is mirrored on a turn. Keep the sunlight
        // coming from the upper left in either view.
        row[j].normal.x *= f.facing;
    }
}

static void emit(Vertex vertex, Color base)
{
    Vector3 n = vertex.normal;
    float light = -.44f*n.x+.73f*n.y+.52f*n.z;
    float shine = fmaxf(0,-.25f*n.x+.42f*n.y+.87f*n.z);
    shine *= shine;
    shine *= shine;
    shine = 82*shine*shine*shine;
    float shade = (.72f+.29f*light)*fminf(1,.14f+2.95f*fabsf(n.z));
    rlColor4ub(fminf(255,base.r*shade+shine),fminf(255,base.g*shade+shine),
               fminf(255,base.b*shade+shine+16*(1-shade)),255);
    rlVertex3f(vertex.p.x,vertex.p.y,vertex.p.z);
}

void life_ring(Vector3 grip, float scale, float seconds)
{
    float yaw = .59f+.18f*sinf(2*PI*seconds/4);
    float pitch = -.22f+.08f*cosf(2*PI*seconds/3);
    Frame f = {grip,scale,cosf(yaw),sinf(yaw),cosf(pitch),sinf(pitch),patrol_left(seconds) ? -1 : 1};
    Vertex rows[2][SIDES];
    for (int rope = 0; rope < 2; ++rope) {
        int sides = rope ? SIDES/2 : SIDES;
        rlCheckRenderBatchLimit(SECTIONS*sides*4);
        rlSetTexture(rlGetTextureIdDefault());
        rlBegin(RL_QUADS);
        section(rows[0],f,0,rope);
        for (int i = 0; i < SECTIONS; ++i) {
            Vertex *a = rows[i%2], *b = rows[1-i%2];
            section(b,f,i+1,rope);
            int band = i%(SECTIONS/4);
            Color color = rope ? (Color){186,123,49,255} :
                          band >= 7 && band < 13 ? (Color){255,45,33,255} :
                          (Color){255,250,231,255};
            for (int j = 0; j < sides; ++j) {
                int k = (j+1)%sides;
                emit(a[j],color);
                emit(b[j],color);
                emit(b[k],color);
                emit(a[k],color);
            }
        }
        rlEnd();
        rlSetTexture(0);
    }
}
