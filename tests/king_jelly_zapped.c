/* HEX-93: the zapped look. The review can't touch the renderer, so this file stands in for
 * two of its functions: pose_actors fills the cast sheet as always and then draws the
 * victim's cell again, and draw_home_fish does the same for a small fish. Depth, shadows,
 * the night tint and the click target stay the town's own. */
#include "king_jelly_zapped.h"
#include "core/housing.h"
#include "render/civilian.h"
#include "render/rides.h"

void plain_actors(const Game *g, const Art *art);
void plain_home_fish(const Art *art, Rectangle box, const CityHome *home, bool left,
                     FishPose pose, float phase, Color tint);
#define pose_actors plain_actors
#define draw_home_fish plain_home_fish
#include "render/actors.c"
#include "render/fur.c"
#undef pose_actors
#undef draw_home_fish

Zapped zapped = {-1,-1,0};
static struct {
    const KingArt *king;
    RenderTexture2D stage; // The whole figure on the left. On the right just the head.
    RenderTexture2D fish;  // One finished cell for a small fish.
    Texture2D skeleton;    // SpongeBob's supplied costume. Nobody else has one.
    Shader shader;
    int area, eyes, look;
} zap;

/* Eyes and mouth in the standing pose, in street pixels from the feet, y up. The bones
 * need them for the sockets and teeth, the soot leaves the eyes white. This row and the
 * rig is all it takes per resident. */
typedef struct { float x, y, rx, ry; } Oval;
typedef struct {
    Oval eye[2];
    float x, y, width; // The mouth.
    float chin;        // Where the skull ends if the head is part of the body.
    bool vivid;        // The whites of their eyes aren't white.
} Look;
static const Look looks[RESIDENT_COUNT] = {
    [KRABS] = {{{-5.8f,55,2.6f,9},{-.2f,55,2.6f,9}},0,32,9,0,false},
    [SPONGEBOB] = {{{-1.5f,52.4f,5.6f,6.4f},{10.3f,54,5.2f,5.4f}},3,38,0,0,false},
    [DAVE] = {{{3.2f,66,3.4f,4.9f},{14,67.5f,2.8f,4.1f}},9.5f,56.7f,15,48,false},
    [PATRICK] = {{{6.2f,62.3f,2.9f,5.2f},{12.1f,62,2.3f,4.7f}},10,54,9,0,false},
    [SQUIDWARD] = {{{3.7f,73.7f,2.7f,2.5f},{9.6f,74.7f,2.1f,1.7f}},1,66,14,0,false},
    [SANDY] = {{{0,56.4f,2.1f,2.2f},{4,56.5f,1.6f,2.1f}},2.8f,48.5f,8,0,false},
    [JUDY] = {{{2.8f,62.8f,2.3f,3.4f},{8.2f,63,1.9f,3.2f}},6.8f,57,10,51,false},
    [HARRY] = {{{6.4f,66,2.5f,2.2f},{13,67,2.1f,2.1f}},10.5f,58.7f,14,48,false},
    [PLANKTON] = {{{.6f,27.3f,2.5f,3.9f}},0,18,5,13,true},
    [LARRY] = {{{5.6f,72.2f,1.2f,3.1f},{8.4f,72.4f,1.4f,3}},6.8f,66,6,0,true},
    [PUFF] = {{{-2.3f,56.6f,2.4f,4.1f},{5.2f,58.6f,2.4f,3.9f}},6,51,9,0,false},
    [OFFICER_TALL] = {{{-1.1f,61,5.9f,4.3f},{9.8f,60.2f,4,3.5f}},6,52,13,0,false},
    [OFFICER_SHORT] = {{{-1.1f,52.2f,5.9f,3.7f},{10.4f,52.7f,4.7f,2.8f}},6,44.5f,14,0,false},
    [NEPTUNE] = {{{5.6f,85.2f,1.5f,1.1f},{10.4f,85.2f,1.1f,1.1f}},7,79,7,0,false},
    [PEARL] = {{{-9.6f,69.9f,6,5.4f}},20,61.5f,40,0,false},
    [GENE] = {{{.5f,63.1f,2.8f,2.4f},{5.8f,63.1f,2.6f,2.4f}},4.5f,55,10,0,false},
    [MAN_RAY] = {{{5,70.2f,2.5f,1.6f},{10,70.2f,2.2f,1.6f}},6,65.5f,8,0,true},
    [FRANK] = {{{1.9f,70.8f,3.3f,4.4f},{8.1f,70.9f,2.6f,4}},6,63,9,47,false},
    [MARTHA] = {{{2.9f,62.9f,2.2f,3.2f},{7.9f,63.1f,2,3}},7,56.7f,11,52,false},
    [TOMMY] = {{{3.8f,66.6f,3.1f,3.1f},{12.8f,67.4f,2.3f,1.7f}},10,60.5f,15,51,false},
};

// The same for the small fish, in fractions of their display box. back is where the
// head ends behind the eyes. tools/king_jelly.py takes them from the crowd's own designs.
static const struct { float eye[2][4], back; } fish_faces[CIVILIAN_LOOKS] = {
#include "king_jelly_fish.inc"
};

static const char *const shader_code =
    "#version 330\n"
    "in vec2 fragTexCoord; in vec4 fragColor; out vec4 finalColor;\n"
    "uniform sampler2D texture0;\n"
    "uniform vec4 area;\n"     // Of the cell, in the texture. Negative height: it's upside down.
    "uniform vec4 eyes[2];\n"  // Center and radii, in street pixels from the corner of the cell.
    "uniform vec4 look;\n"     // 0 x-ray, 1 skull, 2 soot; closed eyes; how clean; chin or vivid.
    "float n(vec2 p){ return fract(sin(dot(floor(p),vec2(12.9898,78.233)))*43758.5453); }\n"
    // Soft lumps instead of squares.
    "float lumps(vec2 p){ vec2 f=fract(p); f=f*f*(3.-2.*f);\n"
    "  return mix(mix(n(p),n(p+vec2(1.,0.)),f.x),mix(n(p+vec2(0.,1.)),n(p+vec2(1.)),f.x),f.y); }\n"
    "vec4 at(vec2 p){\n"
    "  vec2 u=p/144.; if(any(lessThan(u,vec2(0.)))||any(greaterThan(u,vec2(1.)))) return vec4(0.);\n"
    "  if(look.x>.5&&look.x<1.5&&look.w>0.&&p.y>look.w+2.5*sin(p.x*.11)) return vec4(0.);\n"
    "  return texture(texture0,area.xy+u*area.zw); }\n"
    // The faintest and the strongest coverage within a distance.
    "vec2 reach(vec2 p,float d){ float a=at(p).a; vec2 r=vec2(a);\n"
    "  for(int i=0;i<16;i++){ float t=float(i)*.3927; a=at(p+d*vec2(cos(t),sin(t))).a; r=vec2(min(r.x,a),max(r.y,a)); }\n"
    "  return r; }\n"
    "void main(){\n"
    "  vec2 p=fragTexCoord*144.; vec4 c=at(p); c.rgb/=max(c.a,.001); float lum=dot(c.rgb,vec3(.30,.59,.11)); vec3 rgb; float a;\n"
    "  if(look.x<.5){\n"
    // The body goes dark, its own ink lights up, and a cyan edge runs around it.
    "    vec2 near=reach(p,1.3), wide=reach(p,3.2);\n"
    "    float ink=(1.-smoothstep(.10,.30,lum))*c.a;\n"
    "    rgb=mix(vec3(.035,.05,.17),vec3(.10,.42,.78),ink*.8);\n"
    "    rgb=mix(rgb,vec3(.86,1.,1.),c.a-min(near.x,c.a));\n"
    "    a=max(c.a,.95*near.y); rgb=mix(vec3(.10,.90,.96),rgb,c.a);\n"
    "    float halo=.38*wide.y*(1.-a); rgb=(rgb*a+vec3(.10,.85,1.)*halo)/max(.001,a+halo); a+=halo;\n"
    "  } else if(look.x<1.5){\n"
    // A skull in the shape of this very head: bone inside, ink around it, shade on the right.
    "    float bone=reach(p,3.4).x, ink=reach(p,1.7).x, lit=min(bone,reach(p+vec2(4.6,2.),3.4).x);\n"
    "    rgb=mix(vec3(.0),mix(vec3(.66,.66,.69),vec3(.95),lit),bone); a=ink;\n"
    "  } else {\n"
    // Charred. The ink stays blackest, so the drawing can still be read.
    "    vec3 soot=mix(vec3(.05,.045,.06),vec3(.27,.25,.28),smoothstep(.10,.95,lum));\n"
    "    soot*=.84+.34*lumps(p*.16)*lumps(p*.31+7.);\n"
    "    for(int i=0;i<2;i++){\n"
    "      vec2 e=(p-eyes[i].xy)/max(eyes[i].zw,vec2(.001)); float in_=1.-smoothstep(.93,1.03,length(e));\n"
    // Warm skin and cheeks reach into the ovals. They aren't part of the eye.
    "      if(look.w<.5) in_*=1.-step(.78,c.r)*step(c.b,.42);\n"
    "      vec3 lid=mix(vec3(.17,.155,.18),vec3(.02),smoothstep(.62,.40,abs(e.y-.42+.5*e.x*e.x)*eyes[i].w*.55));\n"
    "      if(eyes[i].z>0.) soot=mix(soot,mix(c.rgb,lid,look.y),in_*c.a);\n"
    "    }\n"
    // It comes off in flakes, from the head down.
    "    float gone=look.z*1.8-.62*lumps(p*.19+3.)-1.05*(p.y-25.)/95.;\n"
    "    rgb=mix(soot,c.rgb,smoothstep(-.02,.06,gone)); a=c.a;\n"
    "  }\n"
    "  finalColor=vec4(rgb*a,a)*fragColor.a;\n"
    "}\n";

bool zapped_load(const KingArt *king, const char *skeleton)
{
    zap.king = king;
    zap.skeleton = LoadTexture(skeleton);
    zap.stage = LoadRenderTexture(2*SIDE,SIDE);
    zap.fish = LoadRenderTexture(SIDE,SIDE);
    zap.shader = LoadShaderFromMemory(NULL,shader_code);
    if (!IsTextureValid(zap.skeleton) || !IsRenderTextureValid(zap.stage) ||
        !IsRenderTextureValid(zap.fish) || !IsShaderValid(zap.shader)) return false;
    zap.area = GetShaderLocation(zap.shader,"area");
    zap.eyes = GetShaderLocation(zap.shader,"eyes");
    zap.look = GetShaderLocation(zap.shader,"look");
    SetTextureFilter(zap.skeleton,TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(zap.stage.texture,TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(zap.fish.texture,TEXTURE_FILTER_BILINEAR);
    return zap.area >= 0 && zap.eyes >= 0 && zap.look >= 0;
}

void zapped_unload(void)
{
    UnloadTexture(zap.skeleton);
    UnloadRenderTexture(zap.stage);
    UnloadRenderTexture(zap.fish);
    UnloadShader(zap.shader);
}

/* ---- how the body moves --------------------------------------------------- */

typedef struct {
    bool bones, bright;   // Bones and the usual colors take turns.
    float wild;           // Arms and legs flung out, 0 to 1.
    float hop, jolt, stretch, sway;
    float shut, clean;
} Shock;

static Shock shock_at(float f)
{
    Shock s = {.stretch=1};
    if (f < BONES_TICKS) {
        int beat = (int)f/4;
        s.bones = beat%2 == 0;
        s.bright = !s.bones;
        s.wild = ease(f,-1,2);
        s.hop = 7*sinf(PI*fminf(1,(f+3)/(BONES_TICKS+3)))+1.5f*(((int)f/2)%2);
        s.jolt = ((int)f/2)%2 ? 1.3f : -1.3f;
        s.stretch = 1.04f;
        return s;
    }
    f -= BONES_TICKS;
    // Down on their feet again, with a bend in the knees.
    s.wild = 1-ease(f,0,7);
    s.stretch = 1-.13f*pulse(f,4,4,9);
    if (f < SOOT_TICKS) {
        s.shut = fmaxf(pulse(f,20,2.5f,2.5f),pulse(f,29,2.5f,2.5f));
        s.stretch += .035f*pulse(f,40,5,3)-.05f*pulse(f,45,3,5); // A little cough.
        return s;
    }
    f -= SOOT_TICKS;
    s.clean = f/(SHAKE_TICKS-5);
    s.shut = 1-ease(f,2,5); // Squeezed shut for the first jerk.
    float env = ease(f,0,3)*(1-ease(f,SHAKE_TICKS-7,SHAKE_TICKS));
    s.sway = 7.5f*env*sinf(f*2*PI/5.6f);
    return s;
}

// From the standing pose to this moment. Street pixels from the feet, y up.
static Vector2 shocked(const Shock *s, Vector2 p, float height)
{
    float u = fmaxf(0,p.y/height);
    return (Vector2){p.x*(2-s->stretch)+s->jolt+s->sway*powf(u,1.2f),p.y*s->stretch+s->hop};
}

static Vector2 in_cell(Vector2 p) { return (Vector2){CELL*.5f+p.x,BASE-p.y}; }

/* ---- limbs --------------------------------------------------------------- */

// Every rig uses the same words: BN_SHOULDER_L, BN_KNEE_R and so on.
static bool part_of(const char *name, bool arm, char side)
{
    size_t n = strlen(name);
    if (n < 5 || strncmp(name,"BN_",3) || name[n-2] != '_' || name[n-1] != side) return false;
    return arm ? strstr(name,"SHOULDER") || strstr(name,"ELBOW") || strstr(name,"WRIST") || strstr(name,"FINGER") :
                 leg(name);
}

static bool in_head(const char *name)
{
    return !strncmp(name,"BN_",3) && (strstr(name,"HEAD") || strstr(name,"EYE") || strstr(name,"MOUTH"));
}

static void swing(const RigData *r, RigMatrix *pose, bool arm, char side, Vector2 at, float angle)
{
    float c = cosf(angle), s = sinf(angle);
    for (int i = 0; i < r->bones; ++i) {
        if (!part_of(r->names[i],arm,side)) continue;
        for (int j = 0; j < 4; ++j) {
            float u = pose[i].m[0][j]-(j == 3)*at.x, v = pose[i].m[1][j]-(j == 3)*at.y;
            pose[i].m[0][j] = c*u-s*v+(j == 3)*at.x;
            pose[i].m[1][j] = s*u+c*v+(j == 3)*at.y;
        }
    }
}

// The point of a joint's drawing that is farthest from it.
static Vector2 far_end(const RigData *r, const RigMatrix *pose, int joint)
{
    Vector2 at = pivot(&pose[joint]), best = at;
    float most = 0;
    for (int i = 0; i < r->vertices; ++i) {
        if (r->points[i].joints[0] != joint) continue;
        Vector3 v = vertex(&r->points[i],pose);
        float d = hypotf(v.x-at.x,v.y-at.y);
        if (d > most) {
            most = d;
            best = (Vector2){v.x,v.y};
        }
    }
    return best;
}

typedef struct { Vector2 at[4]; int count; } Chain;

static Chain limb(const RigData *r, const RigMatrix *pose, bool arm, char side)
{
    static const char *const words[2][3] = {{"THIGH","KNEE","FOOT"},{"SHOULDER","ELBOW","WRIST"}};
    Chain c = {.count=0};
    int last = -1;
    for (int i = 0; i < 3; ++i) {
        char name[24];
        snprintf(name,sizeof name,"BN_%s_%c",words[arm][i],side);
        int joint = rig_joint(r,name);
        if (joint < 0) continue;
        c.at[c.count++] = pivot(&pose[joint]);
        last = joint;
    }
    if (arm && last >= 0) c.at[c.count++] = far_end(r,pose,last);
    return c;
}

static float turn_to(float from, float to) { return remainderf(to-from,2*PI); }

// Arms up and out, legs apart, whatever they were doing.
static void fling(const RigData *r, RigMatrix *pose, float amount, float shiver)
{
    if (amount <= 0) return;
    Chain arm[2] = {limb(r,pose,true,'L'),limb(r,pose,true,'R')};
    Chain legs[2] = {limb(r,pose,false,'L'),limb(r,pose,false,'R')};
    for (int i = 0; i < 2; ++i) {
        char side = i ? 'R' : 'L';
        if (arm[i].count > 1) {
            const Vector2 *a = arm[i].at, end = a[arm[i].count-1];
            float out = arm[i].count == arm[!i].count && a->x > arm[!i].at->x ? 1 : -1;
            float goal = out > 0 ? .50f+shiver : PI-.50f+shiver;
            swing(r,pose,true,side,*a,amount*turn_to(atan2f(end.y-a->y,end.x-a->x),goal));
        }
        if (legs[i].count > 1) {
            float out = legs[i].at->x > legs[!i].at->x ? 1 : -1;
            swing(r,pose,false,side,*legs[i].at,amount*out*.24f);
        }
    }
}

/* ---- the cell ------------------------------------------------------------ */

static void heads(const RigData *r, const Vector3 *points, Texture2D texture)
{
    rlSetTexture(texture.id);
    rlBegin(RL_TRIANGLES);
    rlColor4ub(255,255,255,255);
    bool separate = rig_joint(r,"BN_HEAD") >= 0 || rig_joint(r,"BN_HEAD_HEAD") >= 0;
    for (int i = 0; i < r->body_triangles; ++i) {
        const char *name = r->names[r->points[r->indices[3*i]].joints[0]];
        if (separate ? !in_head(name) : part_of(name,true,'L') || part_of(name,true,'R')) continue;
        for (int j = 0; j < 3; ++j) {
            int v = r->indices[3*i+j];
            rlTexCoord2f(r->points[v].uv[0],r->points[v].uv[1]);
            rlVertex3f(points[v].x,points[v].y,points[v].z);
        }
    }
    rlEnd();
    rlSetTexture(0);
}

// One pass of the shader over a cell of the sheet that's being drawn.
static void pass(float kind, const Shock *s, const Look *look, float height, bool head, Vector2 to)
{
    float w = .5f, x = head ? .5f : 0;
    float area[4] = {x,1,w,-1};
    float eyes[8] = {0}, state[4] = {kind,s->shut,s->clean,0};
    for (int i = 0; i < 2 && look; ++i) {
        const Oval *e = &look->eye[i];
        Vector2 p = in_cell(shocked(s,(Vector2){e->x,e->y},height));
        eyes[4*i] = p.x;
        eyes[4*i+1] = p.y;
        eyes[4*i+2] = e->rx;
        eyes[4*i+3] = e->ry;
    }
    if (head && look && look->chin > 0) state[3] = in_cell(shocked(s,(Vector2){0,look->chin},height)).y;
    if (!head && look) state[3] = look->vivid;
    BeginShaderMode(zap.shader);
    SetShaderValue(zap.shader,zap.area,area,SHADER_UNIFORM_VEC4);
    SetShaderValueV(zap.shader,zap.eyes,eyes,SHADER_UNIFORM_VEC4,2);
    SetShaderValue(zap.shader,zap.look,state,SHADER_UNIFORM_VEC4);
    rlSetTexture(zap.stage.texture.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    static const Vector2 corners[4] = {{0,0},{0,1},{1,1},{1,0}};
    for (int i = 0; i < 4; ++i) {
        rlTexCoord2f(corners[i].x,corners[i].y);
        rlVertex2f(to.x+corners[i].x*SIDE,to.y+corners[i].y*SIDE);
    }
    rlEnd();
    rlSetTexture(0);
    EndShaderMode();
}

static void bone(Vector2 from, Vector2 to, float width)
{
    float dx = to.x-from.x, dy = to.y-from.y, l = hypotf(dx,dy);
    if (l < 2) return;
    draw_part(zap.king,BONE,(Vector2){(from.x+to.x)*.5f,(from.y+to.y)*.5f},(Vector2){6,16},
              (Vector2){width,l/25},atan2f(-dx,dy)*RAD2DEG,WHITE);
}

static void hand(Vector2 from, Vector2 to, float size)
{
    draw_part(zap.king,BONE_HAND,to,(Vector2){9,7},(Vector2){size,size},
              atan2f(from.x-to.x,to.y-from.y)*RAD2DEG,WHITE);
}

// Everything between the dark body and the skull, on the joints of the rig.
static void skeleton(const RigData *r, const RigMatrix *pose, const Shock *s, int who)
{
    float scale = cast_info[who].scale, floor = cast_info[who].floor, height = cast_info[who].height;
    float size = fmaxf(.42f,fminf(.7f,height/150));
    Vector2 top = {0}, hip = {0};
    int shoulders = 0;
    #define PLACE(p) in_cell(shocked(s,(Vector2){(p).x*scale,((p).y-floor)*scale},height))
    for (int side = 0; side < 2; ++side) {
        Chain c = limb(r,pose,false,side ? 'R' : 'L');
        if (c.count < 2) continue;
        for (int i = 0; i+1 < c.count; ++i) bone(PLACE(c.at[i]),PLACE(c.at[i+1]),size*.85f);
        Vector2 heel = PLACE(c.at[c.count-1]);
        draw_part(zap.king,BONE_FOOT,heel,(Vector2){4.5f,4},(Vector2){size*1.25f,size*1.25f},0,WHITE);
        hip.x += .5f*PLACE(c.at[0]).x;
        hip.y += .5f*PLACE(c.at[0]).y;
    }
    if (hip.y <= 0 && rig_joint(r,"BN_HIP") >= 0) hip = PLACE(pivot(&pose[rig_joint(r,"BN_HIP")]));
    Chain arms[2] = {limb(r,pose,true,'R'),limb(r,pose,true,'L')};
    for (int i = 0; i < 2; ++i) {
        if (arms[i].count < 2) continue;
        top.x += PLACE(arms[i].at[0]).x;
        top.y += PLACE(arms[i].at[0]).y;
        ++shoulders;
    }
    if (shoulders && hip.y > 0) {
        top.x /= shoulders;
        top.y = top.y/shoulders-3;
        float tall = fmaxf(12,hip.y+3-top.y);
        draw_part(zap.king,RIBS,(Vector2){(top.x+hip.x)*.5f,top.y},(Vector2){15,1},
                  (Vector2){fminf(1.05f,tall/33*1.05f),tall/33},0,WHITE);
    }
    for (int i = 0; i < 2; ++i) {
        int n = arms[i].count;
        if (n < 2) continue;
        for (int j = 0; j+1 < n; ++j) {
            Vector2 a = PLACE(arms[i].at[j]), b = PLACE(arms[i].at[j+1]);
            if (j+2 == n) {
                // The last stretch includes the hand.
                Vector2 wrist = {a.x+(b.x-a.x)*.62f,a.y+(b.y-a.y)*.62f};
                bone(a,wrist,size*.8f);
                hand(a,wrist,size*1.2f);
            } else bone(a,b,size*.85f);
        }
    }
    #undef PLACE
}

static void skull_face(const Look *look, const Shock *s, float height)
{
    Vector2 middle = {0};
    int eyes = 0;
    for (int i = 0; i < 2; ++i) {
        const Oval *e = &look->eye[i];
        if (e->rx <= 0) continue;
        Vector2 p = in_cell(shocked(s,(Vector2){e->x,e->y},height));
        draw_part(zap.king,SOCKET,p,(Vector2){8.5f,9.5f},(Vector2){e->rx/6.2f,e->ry/7.2f},0,WHITE);
        middle.x += p.x;
        middle.y = fmaxf(middle.y,p.y+e->ry);
        ++eyes;
    }
    if (eyes == 2) draw_part(zap.king,NOSE_HOLE,(Vector2){middle.x/2,middle.y+1},(Vector2){4.5f,2},
                             (Vector2){.8f,.8f},0,WHITE);
    if (look->width > 0) {
        float w = look->width/31;
        draw_part(zap.king,TEETH,in_cell(shocked(s,(Vector2){look->x,look->y},height)),(Vector2){17,6.5f},
                  (Vector2){w,fmaxf(.55f,w)},0,WHITE);
    }
}

static void open_cell(RenderTexture2D sheet, Vector2 at)
{
    BeginTextureMode(sheet);
    BeginScissorMode((int)at.x,(int)at.y,SIDE,SIDE);
    ClearBackground(BLANK);
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
}

static void close_cell(void)
{
    EndBlendMode();
    EndScissorMode();
    EndTextureMode();
}

static void begin_bones(Vector2 at)
{
    rlPushMatrix();
    rlTranslatef(at.x,at.y,0);
    rlScalef(SS,SS,1);
}

static void zap_resident(const Game *g, const Art *art, int who, float frame)
{
    Cast *cast = art->cast;
    const RigData *r = &cast->models[is_bot(who) ? BOT_RED : is_officer(who) ? OFFICER_TALL : who];
    const Look *look = &looks[who];
    Shock s = shock_at(frame);
    float scale = cast_info[who].scale, floor = cast_info[who].floor, height = cast_info[who].height;
    float width = who == OFFICER_SHORT ? 1.24f : 1;
    RigMatrix pose[48];
    rig_sample(r,IDLE,who == PATRICK ? 36 : 0,pose);
    if (who == PLANKTON) center_plankton(r,pose);
    fling(r,pose,s.wild,frame < BONES_TICKS ? .10f*sinf(frame*2.9f) : 0);

    Vector3 points[2048];
    for (int cell = 0; cell < 2; ++cell) {
        for (int i = 0; i < r->vertices; ++i) {
            Vector3 v = vertex(&r->points[i],pose);
            Vector2 p = in_cell(shocked(&s,(Vector2){v.x*scale*width,(v.y-floor)*scale},height));
            points[i] = (Vector3){SS*(p.x+CELL*cell),SS*p.y,-.5f+.09f*v.z};
        }
        if (!cell) begin_sheet(zap.stage,cast->cutout);
        if (!cell) triangles(r,points,0,r->body_triangles,cast->skin[who],false);
        else if (who == SPONGEBOB) triangles(r,points,0,r->body_triangles,zap.skeleton,false);
        else heads(r,points,cast->skin[who]);
        if (is_officer(who))
            officer_head(cast,g,who,&pose[rig_joint(r,"BN_HEAD")],
                         SS*(CELL*(cell+.5f)+s.jolt),SS*(BASE-s.hop),scale,width);
    }
    EndShaderMode();
    end_sheet();

    for (int copy = 0; copy < (who == PEARL ? 2 : 1); ++copy) {
        int cell = copy ? PEARL_RIGHT : sheet_cell(who);
        Vector2 at = {cell%COLS*SIDE,cell/COLS*SIDE};
        open_cell(cast->sheet,at);
        if (s.bones) {
            pass(0,&s,look,height,false,at);
            if (who == SPONGEBOB)
                DrawTexturePro(zap.stage.texture,(Rectangle){SIDE,0,SIDE,-SIDE},(Rectangle){at.x,at.y,SIDE,SIDE},
                               (Vector2){0},0,WHITE);
            else if (!is_bot(who)) { // The robots have no bones. Their wiring lights up instead.
                begin_bones(at);
                skeleton(r,pose,&s,who);
                rlPopMatrix();
                pass(1,&s,look,height,true,at);
                begin_bones(at);
                skull_face(look,&s,height);
                rlPopMatrix();
            }
        } else {
            // In their usual colors they are lit up for a moment, afterwards they're black.
            pass(2,&s,look,height,false,at);
            if (s.bright) {
                DrawTexturePro(zap.stage.texture,(Rectangle){0,0,SIDE,-SIDE},(Rectangle){at.x,at.y,SIDE,SIDE},
                               (Vector2){0},0,WHITE);
                BeginBlendMode(BLEND_ADDITIVE);
                DrawTexturePro(zap.stage.texture,(Rectangle){0,0,SIDE,-SIDE},(Rectangle){at.x,at.y,SIDE,SIDE},
                               (Vector2){0},0,(Color){96,150,150,255});
                EndBlendMode();
            }
        }
        close_cell();
    }
}

/* ---- small fish ----------------------------------------------------------- */

static void zap_fish(const Art *art, const CityHome *home, float frame)
{
    int look = home->look;
    Texture2D texture = art->civilians[civilian_sheet(look)];
    if (!texture.id) return;
    Shock s = shock_at(frame);
    Rectangle src = civilian_frame(look,FISH_WAIT,0);
    float w = civilian_width(look), foot = civilian_foot(look,false).x, back = (fish_faces[look].back-foot)*w;
    Look face = {.vivid=true};
    for (int i = 0; i < 2; ++i) {
        const float *e = fish_faces[look].eye[i];
        face.eye[i] = (Oval){(e[0]-foot)*w,78*(1-e[1]),e[2]*w,e[3]*78};
    }
    BeginTextureMode(zap.stage);
    ClearBackground(BLANK);
    // The sprites have soft edges. Keep their coverage while the colors are multiplied in.
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA,RL_ONE_MINUS_SRC_ALPHA,RL_ONE,RL_ONE_MINUS_SRC_ALPHA,RL_FUNC_ADD,RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    enum { SLICES = 8 };
    rlSetTexture(texture.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    for (int i = 0; i < SLICES; ++i) {
        static const int corners[4][2] = {{0,0},{0,1},{1,1},{1,0}};
        for (int j = 0; j < 4; ++j) {
            float u = corners[j][0], v = (i+corners[j][1])/(float)SLICES;
            Vector2 p = in_cell(shocked(&s,(Vector2){(u-foot)*w,78*(1-v)},78));
            rlTexCoord2f((src.x+u*src.width)/texture.width,(src.y+v*src.height)/texture.height);
            rlVertex2f(SS*p.x,SS*p.y);
        }
    }
    rlEnd();
    rlSetTexture(0);
    EndBlendMode();
    EndTextureMode();

    open_cell(zap.fish,(Vector2){0,0});
    if (s.bones) {
        pass(0,&s,&face,78,false,(Vector2){0,0});
        begin_bones((Vector2){0,0});
        #define PLACE(x,y) in_cell(shocked(&s,(Vector2){x,y},78))
        // Everybody has a lip, so the skull hangs on that. The rest follows below it.
        Vector2 lip = civilian_mouth((Rectangle){-foot*w,0,w,78},look,false,FISH_WAIT,0);
        float deep = fmaxf(14,fminf(34,lip.x-back)), kx = deep/39, k = fmaxf(.5f,fminf(.8f,.35f+.5f*kx));
        float top = 78-lip.y, spine = lip.x-23*kx, low = 17, tall = fmaxf(14,top-4-low);
        for (int side = -1; side <= 1; side += 2) {
            bone(PLACE(side*4.f,low),PLACE(side*4.6f,4),.42f);
            draw_part(zap.king,BONE_FOOT,PLACE(side*4.6f,4),(Vector2){4.5f,4},(Vector2){.55f,.55f},0,WHITE);
            bone(PLACE(spine+side*9*k,top-9),PLACE(spine+side*16*k,top-21),.4f);
            hand(PLACE(spine+side*9*k,top-9),PLACE(spine+side*17*k,top-23),.58f);
        }
        draw_part(zap.king,FISH_BONES,PLACE(spine,top-1),(Vector2){15.5f,1},(Vector2){k*.82f,tall/38},0,WHITE);
        draw_part(zap.king,FISH_SKULL,PLACE(lip.x,top),(Vector2){41,20},(Vector2){kx,k},0,WHITE);
        #undef PLACE
        rlPopMatrix();
    } else {
        pass(2,&s,&face,78,false,(Vector2){0,0});
        if (s.bright) {
            DrawTexturePro(zap.stage.texture,(Rectangle){0,0,SIDE,-SIDE},(Rectangle){0,0,SIDE,SIDE},(Vector2){0},0,WHITE);
            BeginBlendMode(BLEND_ADDITIVE);
            DrawTexturePro(zap.stage.texture,(Rectangle){0,0,SIDE,-SIDE},(Rectangle){0,0,SIDE,SIDE},(Vector2){0},0,
                           (Color){96,150,150,255});
            EndBlendMode();
        }
    }
    close_cell();
}

static const CityHome *zapped_home(const Game *g)
{
    bool on = zapped.home >= 0 && zapped.frame >= 0 && zapped.frame < ZAPPED_TICKS;
    return on && g->city ? city_home(g->city,zapped.home) : NULL;
}

static CityId victim; // The fish that draw_home_fish has to swap for the finished cell.

void pose_actors(const Game *g, const Art *art)
{
    plain_actors(g,art);
    if (zapped.who >= 0 && zapped.frame >= 0 && zapped.frame < ZAPPED_TICKS)
        zap_resident(g,art,zapped.who,zapped.frame);
    const CityHome *home = zapped_home(g);
    victim = home ? home->id : 0;
    if (home) zap_fish(art,home,zapped.frame);
}

void draw_home_fish(const Art *art, Rectangle box, const CityHome *home, bool left,
                    FishPose pose, float phase, Color tint)
{
    if (!victim || home->id != victim) {
        plain_home_fish(art,box,home,left,pose,phase,tint);
        return;
    }
    float z = box.height/78, x = box.x+box.width*civilian_foot(home->look,left).x;
    BeginShaderMode(art->cast->resolve);
    DrawTexturePro(zap.fish.texture,(Rectangle){0,0,left ? -SIDE : SIDE,-SIDE},
                   (Rectangle){x-CELL*.5f*z,box.y+box.height-BASE*z,CELL*z,CELL*z},(Vector2){0},0,tint);
    EndShaderMode();
}

void draw_zapped_cell(const Art *art, Vector2 feet, float zoom)
{
    int cell = zapped.who >= 0 ? sheet_cell(zapped.who) : 0;
    Texture2D t = zapped.who >= 0 ? art->cast->sheet.texture : zap.fish.texture;
    // Render textures are upside down.
    Rectangle src = {cell%COLS*SIDE,t.height-(cell/COLS+1)*SIDE,SIDE,-SIDE};
    BeginShaderMode(art->cast->resolve);
    DrawTexturePro(t,src,(Rectangle){feet.x-CELL*.5f*zoom,feet.y-BASE*zoom,CELL*zoom,CELL*zoom},(Vector2){0},0,WHITE);
    EndShaderMode();
}

/* ---- sparks and smoke ----------------------------------------------------- */

static float dice(int a, int b)
{
    float v = sinf(a*12.9898f+b*78.233f)*43758.5453f;
    return v-floorf(v);
}

static float fade_in_out(float t, float in, float out) { return ease(t,0,in)*(1-ease(t,out,1)); }

// The supplied robots short-circuit with the same bolts and puffs.
void draw_zap_effects(const Art *art, Rectangle box, float f)
{
    static const Rectangle bolts[] = {{100,165,48,50},{90,218,60,33}};
    static const Rectangle puffs[] = {{95,136,33,24},{151,177,48,35},{101,106,19,19}};
    Texture2D sheet = art->cast->drum;
    float z = zoom_scale(ZOOM_HOME)*box.height/78, cx = box.x+box.width*.5f;
    z = fmaxf(z*.8f,.1f);
    if (f >= 0 && f < BONES_TICKS)
        for (int i = 0; i < 5; ++i) {
            int n = (int)f/3;
            float a = 2*PI*(i+dice(n,i))/5, size = (15+11*dice(i,n+5))*z;
            Rectangle src = bolts[(n+i)%2];
            float h = size*src.height/src.width;
            Vector2 at = {cx+cosf(a)*(box.width*.5f+13*z),box.y+box.height*.45f+sinf(a)*(box.height*.5f+4*z)};
            DrawTexturePro(sheet,src,(Rectangle){at.x,at.y,size,h},(Vector2){size*.5f,h*.5f},a*RAD2DEG+40*dice(n,i+9),WHITE);
        }
    for (int i = 0; i < 9; ++i) {
        float t = (f-(BONES_TICKS-3+i*7.5f))/36;
        if (t <= 0 || t >= 1) continue;
        Rectangle src = puffs[i%3];
        float size = (17+9*dice(i,3))*(.5f+.95f*t)*z, h = size*src.height/src.width;
        Vector2 at = {cx+((dice(i,1)-.5f)*26+6*sinf(t*5+i))*z,box.y+(8-54*t)*z};
        float dark = .72f+.28f*t;
        DrawTexturePro(sheet,src,(Rectangle){at.x,at.y,size,h},(Vector2){size*.5f,h*.5f},22*sinf(i+t*2),
                       Fade((Color){(unsigned char)(255*dark),(unsigned char)(250*dark),(unsigned char)(255*dark),255},
                            .92f*fade_in_out(t,.12f,.5f)));
    }
    for (int i = 0; i < 14; ++i) {
        // The soot flies off to both sides as they shake.
        float t = (f-(BONES_TICKS+SOOT_TICKS+1+i*1.1f))/13;
        if (t <= 0 || t >= 1) continue;
        Rectangle src = puffs[(i+1)%3];
        float side = i%2 ? 1 : -1, size = (5+5*dice(i,7))*(1+.5f*t)*z, h = size*src.height/src.width;
        Vector2 at = {cx+side*(box.width*.32f+(8+24*dice(i,2))*t*z),box.y+box.height*(.1f+.7f*dice(i,4))+(22*t*t-10*t)*z};
        DrawTexturePro(sheet,src,(Rectangle){at.x,at.y,size,h},(Vector2){size*.5f,h*.5f},side*140*t,
                       Fade((Color){72,66,78,255},1-ease(t,.5f,1)));
    }
}
