/* The supplied characters are paper puppets in 3D: limbs, lids and pupils
 * pass both in front of and behind the face. Skin in joint space, resolve
 * depth in separate transparent cells, then place each cell in the normal
 * street draw order. A character's depth never leaks onto another one. */
#include "game.h"
#include "render/hunt.h"
#include "render/outfit_art.h"
#include "render/rides.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <string.h>

enum { CELL = 144, BASE = 120, SS = 3, COLS = 4, SIDE = CELL*SS };
// The karate, cookoff and allowance panels are mutually exclusive. Share
// their paired preview cells so 25 residents fit in nine rows.
enum { PEARL_RIGHT = GARY_SLOT+1, SITE_FIRST, SHEET_CELLS = SITE_FIRST+TOWN_WORK_LIMIT };
_Static_assert(SHEET_CELLS <= 9*COLS, "Review cast sheet layout before allocating another row");
static int sheet_cell(int slot)
{
    if (slot == CHEF_SPONGE || slot == ALLOWANCE_PEARL) return PREVIEW_SANDY;
    if (slot == CHEF_KING || slot == ALLOWANCE_KRABS) return PREVIEW_SPONGE;
    return slot;
}

enum { GARY_HEIGHT = 38, GARY_SHELL = 108 };
enum { IDLE, WALK, ACTION, SPECIAL, SPONGE_EAT };
enum { BOT_DANCE = 2, BOT_SHORT, BOT_FALL, BOT_EAT, BOT_CHEER };
static const struct {
    const char *name;
    float height, scale, floor, frames_per_tile;
} cast_info[RESIDENT_COUNT] = {
    [KRABS]     = {"krabs",      70,  8.2f,  .02f, 17},
    [SPONGEBOB] = {"spongebob",  68, 10.8f, -.18f, 26},
    [DAVE]      = {"dave",       75, 12.1f,  .02f, 23},
    [PATRICK]   = {"patrick",    78,  9.8f,  .06f, 29},
    [SQUIDWARD] = {"squidward",  90, 11.6f, -.10f, 22},
    [SANDY]     = {"sandy",      78, 10.4f, -.08f, 24},
    [JUDY]      = {"judy",       75, 11.5f,  .02f, 25},
    [HARRY]     = {"harry",      78, 12.6f,  .02f, 21},
    [PLANKTON]  = {"plankton",   52, 11.0f, -.06f, 28},
    [LARRY]     = {"larry",      96,  9.4f, -.10f, 23},
    [PUFF]      = {"puff",       78,  9.4f,  .02f, 26},
    // Reserve room for the fall's smoke (x = 10.94) in the shared cell.
    // The 42-unit stage height maps back to 62 on the street.
    [BOT_RED]   = {"toasterbot", 42, 6.15f, -.55f, 24},
    [BOT_GREEN] = {"toasterbot", 42, 6.15f, -.55f, 24},
    [BOT_BLUE]  = {"toasterbot", 42, 6.15f, -.55f, 24},
    [OFFICER_TALL]  = {"officer", 88, 12.0f, -.06f, 25},
    [OFFICER_SHORT] = {"officer", 74, 10.6f, -.06f, 28},
    [NEPTUNE] = {"neptune", 98, 8.25f, -.25f, 25},
    [PEARL]   = {"pearl",   93, 10.4f, -.04f, 19},
    [GENE]    = {"gene",    80, 11.5f, -.05f, 25},
    [MAN_RAY] = {"manray", 94*MAN_RAY_STAGE, 10.4f*MAN_RAY_STAGE, 0, 17},
    [FRANK]   = {"frank",   78, 12.6f,  .02f, 21},
    [MARTHA]  = {"judy",    75, 11.5f,  .02f, 25}, // Same body, her own skin.
    [TOMMY]   = {"tommy",   75, 12.1f,  .02f, 23},
    [BILL]    = {"bill",    87, 12.6f,  .02f, 21},
    [SQUILLIAM] = {"squilliam", 90, 11.6f, -.10f, 10.2f}
};

static const char *const cutout =
    "#version 330\n"
    "in vec2 fragTexCoord; in vec4 fragColor;\n"
    "uniform sampler2D texture0; out vec4 finalColor;\n"
    "void main(){ vec4 c=texture(texture0,fragTexCoord); if(c.a*fragColor.a < .46) discard;"
    "if(fragColor.r<.5) c.rgb=vec3(c.g*1.22,c.r*.67,c.b+.07);"
    "finalColor=vec4(c.rgb,1); }\n";

// Downsample the transparent stage in premultiplied space. Otherwise a
// thin moving antenna or shoe can alternate between black and invisible.
static const char *const resolve =
    "#version 330\n"
    "in vec2 fragTexCoord; in vec4 fragColor;\n"
    "uniform sampler2D texture0; out vec4 finalColor;\n"
    "void main(){ vec2 p=fragTexCoord, a=dFdx(p)*.24, b=dFdy(p)*.24;"
    "vec4 c=(texture(texture0,p-a-b)+texture(texture0,p-a+b)+"
    "texture(texture0,p+a-b)+texture(texture0,p+a+b))*.25;"
    "finalColor=fragColor*vec4(c.rgb/max(c.a,.001),c.a); }\n";

// Named sockets for the few props attached to a tip rather than the
// origin of a bone. Verify the source skin before using its indices.
enum { RAY_GLOVE = 15, RAY_MOUTH = 48, KING_MOUTH = 78, KING_HAND = 64, BOB_MOUTH = 8, BOB_LEFT = 32, BOB_RIGHT = 89,
       STAR_RIGHT = 34, STAR_LEFT = 40,
       BOB_CROWN = 112, BOB_CROWN_SIDE = 110, BOB_HEM = 114,
       STAR_KNEE = 41, STAR_SHIN = 52, PUFF_FIN = 1010,
       LARRY_LEFT_CLAW = 120, LARRY_CLAW = 125, SANDY_LEFT = 40, SANDY_RIGHT = 88,
       GENE_NEAR_FIN = 21, GENE_FAR_FIN = 41 };
// Tips of the near fins on the plain fish, zero for everyone else.
static const int fins[RESIDENT_COUNT] = {
    [DAVE] = 450, [JUDY] = 200, [FRANK] = 244, [MARTHA] = 200, [TOMMY] = 450, [BILL] = 174
};

static bool socket(const RigData *r, int index, const char *bone)
{
    return index < r->vertices && r->points[index].joints[0] == rig_joint(r,bone);
}

static Vector3 vertex(const RigVertex *v, const RigMatrix *pose);

static Rectangle release_box(const RigData *r, int who)
{
    const RigMatrix *pose = r->clips[0].frames+snow_release(who)*r->bones;
    float l = INFINITY, t = INFINITY, b = -INFINITY, right = -INFINITY;
    for (int i = 0; i < r->vertices; ++i) {
        Vector3 p = vertex(&r->points[i],pose);
        float x = p.x*cast_info[who].scale, y = (cast_info[who].floor-p.y)*cast_info[who].scale;
        l = fminf(l,x);
        t = fminf(t,y);
        right = fmaxf(right,x);
        b = fmaxf(b,y);
    }
    return (Rectangle){l,t,right-l,b-t};
}

bool cast_init(Cast *cast)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if ((is_bot(i) && i != BOT_RED) || i == OFFICER_SHORT) continue;
        char path[1024];
        snprintf(path,sizeof path,"%sassets/desktop/rigs/%s.rig",GetApplicationDirectory(),cast_info[i].name);
        RigData *r = &cast->models[i];
        bool ok = rig_load(r,path) && r->clips[WALK].count;
        if (i == KRABS)
            ok = ok && r->clips[ACTION].count && rig_joint(r,"Cash_BN_HANDL_MONEY") >= 0 &&
                 rig_joint(r,"Cash_BN_EYEMONEY") >= 0 && rig_joint(r,"BN_HEAD") >= 0 &&
                 socket(r,0,"BN_EYEOPEN") && socket(r,15,"BN_EYEOPEN");
        if (i == SPONGEBOB) {
            ok = ok && rig_joint(r,"BN_SHOULDER_R") >= 0 && rig_joint(r,"BN_SHOULDER_L") >= 0 &&
                 rig_joint(r,"BN_ELBOW_R") >= 0 && rig_joint(r,"BN_ELBOW_L") >= 0 &&
                 socket(r,BOB_LEFT,"BN_ELBOW_L") && socket(r,BOB_RIGHT+3,"BN_ELBOW_R") &&
                 socket(r,BOB_CROWN,"BN_BODY") && socket(r,BOB_CROWN_SIDE,"BN_BODY") &&
                 socket(r,BOB_HEM,"BN_BODY") && r->clips[SPONGE_EAT].count == MEAL_TICKS;
            for (int j = 0; j < 4; ++j) ok = ok && socket(r,BOB_MOUTH+j,"BN_MOUTH_OPEN");
            int first = r->body_triangles;
            while (ok && first < r->triangles &&
                   strncmp(r->names[r->points[r->indices[first*3]].joints[0]],"Wand_",5))
                ++first;
            cast->wand_first = first;
            ok = ok && first > r->body_triangles && first < r->triangles && r->clips[SPECIAL].count;
        }
        if (i == SQUIDWARD || i == PLANKTON) ok = ok && rig_joint(r,"BN_HIP") >= 0;
        if (i == PLANKTON)
            ok = ok && r->clips[ACTION].count == DRUM_CYCLE && r->body_triangles < r->triangles;
        if (i == SQUILLIAM)
            ok = ok && r->clips[ACTION].count == 56 && r->clips[SPECIAL].count == GROOM_TICKS &&
                 r->clips[SPONGE_EAT].count == MEAL_TICKS && r->body_triangles < r->triangles &&
                 rig_joint(r,"BN_HEAD") >= 0 && rig_joint(r,"BN_EYES_PUPILS") >= 0;
        if (i == LARRY)
            ok = ok && r->clips[ACTION].count && r->clips[SPECIAL].count && rig_joint(r,"BN_HEAD") >= 0 &&
                 socket(r,LARRY_LEFT_CLAW,"BN_ELBOW_L") && socket(r,LARRY_LEFT_CLAW+4,"BN_ELBOW_L") &&
                 socket(r,LARRY_CLAW,"BN_ELBOW_R") && socket(r,LARRY_CLAW+4,"BN_ELBOW_R");
        if (i == SANDY)
            for (int j = 0; j < 4; ++j)
                ok = ok && socket(r,SANDY_LEFT+j,"BN_ELBOW_L") && socket(r,SANDY_RIGHT+j,"BN_ELBOW_R");
        if (i == NEPTUNE)
            ok = ok && r->clips[ACTION].count == 55 && r->clips[SPECIAL].count == 58 &&
                 socket(r,KING_MOUTH,"BN_MOUTH_AYEAH") && socket(r,KING_MOUTH+3,"BN_MOUTH_AYEAH") &&
                 socket(r,KING_HAND,"BN_ELBOW_L") && socket(r,KING_HAND+3,"BN_ELBOW_L");
        if (i == PEARL)
            ok = ok && r->clips[ACTION].count == 75 && r->clips[SPECIAL].count == MEAL_TICKS &&
                 rig_joint(r,"BN_HEAD") >= 0 && rig_joint(r,"BN_EYES_OPEN") >= 0;
        if (i == GENE)
            ok = ok && r->clips[IDLE].count == 60 && r->clips[WALK].count == 60 &&
                 r->clips[ACTION].count == 69 && r->clips[SPECIAL].count == MEAL_TICKS &&
                 socket(r,0,"BN_HEAD") && socket(r,4,"BN_HEAD") &&
                 rig_joint(r,"BN_SHOULDER_L") >= 0 && rig_joint(r,"BN_SHOULDER_R") >= 0 &&
                 socket(r,GENE_NEAR_FIN,"BN_ELBOW_L") && socket(r,GENE_FAR_FIN,"BN_ELBOW_R");
        if (i == MAN_RAY) {
            ok = ok && r->clips[IDLE].count == 130 && r->clips[WALK].count == 40 &&
                 r->clips[ACTION].count == 70 && r->clips[SPECIAL].count == MEAL_TICKS &&
                 rig_joint(r,"BN_HEAD_HEAD") >= 0 && rig_joint(r,"BN_HEAD_EYES") >= 0 &&
                 rig_joint(r,"BN_SHOULDER_L") >= 0;
            for (int j = 0; j < 4; ++j)
                ok = ok && socket(r,RAY_MOUTH+j,"BN_HEAD_MOUTH") && socket(r,RAY_GLOVE+j,"BN_ELBOW_L");
        }
        if (i == PUFF)
            ok = ok && r->clips[ACTION].count && r->clips[SPECIAL].count && rig_joint(r,"BN_MOUTH_EAT") >= 0 &&
                 socket(r,PUFF_FIN,"BN_ELBOW_R") && rig_joint(r,"BN_SHOULDER_R") >= 0;
        if (i == OFFICER_TALL)
            ok = ok && r->clips[ACTION].count && r->clips[SPECIAL].count && rig_joint(r,"BN_HEAD") >= 0;
        if (is_bot(i))
            ok = ok && rig_joint(r,"BN_BODY") >= 0 && r->clips[BOT_DANCE].count &&
                 r->clips[BOT_SHORT].count && r->clips[BOT_FALL].count &&
                 r->clips[BOT_EAT].count && r->clips[BOT_CHEER].count;
        if (i == LARRY || i == SANDY)
            ok = ok && rig_joint(r,"BN_SHOULDER_L") >= 0 && rig_joint(r,"BN_SHOULDER_R") >= 0 &&
                 rig_joint(r,"BN_ELBOW_L") >= 0 && rig_joint(r,"BN_ELBOW_R") >= 0;
        if (i == PATRICK)
            ok = ok && rig_joint(r,"BN_SHOULDER_R") >= 0 &&
                 socket(r,STAR_RIGHT,"BN_ELBOW_R") && socket(r,STAR_LEFT,"BN_ELBOW_L") &&
                 socket(r,STAR_KNEE,"BN_KNEE_L") && socket(r,STAR_SHIN,"BN_KNEE_R");
        if (fins[i])
            ok = ok && socket(r,fins[i],"BN_SHOULDER_L") && rig_joint(r,"BN_HIP") >= 0;
        if (!ok) {
            TraceLog(LOG_WARNING,"Missing or invalid resident model: %s",path);
            return false;
        }
    }
    char path[1024];
    snprintf(path,sizeof path,"%sassets/desktop/rigs/gary.rig",GetApplicationDirectory());
    if (!rig_load(&cast->gary,path) || !cast->gary.clips[WALK].count ||
        !socket(&cast->gary,GARY_SHELL,"BN_BODY")) {
        TraceLog(LOG_WARNING,"Missing or invalid pet model: %s",path);
        return false;
    }
    snprintf(path,sizeof path,"%sassets/desktop/rigs/worker-walk.rig",GetApplicationDirectory());
    if (!rig_load(&cast->worker_walk,path) || cast->worker_walk.clips[0].count != WORKER_WALK) {
        TraceLog(LOG_WARNING,"Missing or invalid walking worker: %s",path);
        return false;
    }
    snprintf(path,sizeof path,"%sassets/desktop/rigs/worker-work.rig",GetApplicationDirectory());
    if (!rig_load(&cast->worker_work,path) || cast->worker_work.clips[0].count != WORKER_HAMMER) {
        TraceLog(LOG_WARNING,"Missing or invalid hammering worker: %s",path);
        return false;
    }
    cast->cutout = LoadShaderFromMemory(NULL,cutout);
    cast->resolve = LoadShaderFromMemory(NULL,resolve);
    cast->sheet = LoadRenderTexture(SIDE*COLS,SIDE*((SHEET_CELLS+COLS-1)/COLS));
    if (!IsRenderTextureValid(cast->sheet) || !IsShaderValid(cast->cutout) ||
        !IsShaderValid(cast->resolve) || !fur_init(cast) || !rides_init(cast) || !winter_init(cast) ||
        !snow_init(cast)) return false;
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (snow_thrower(i)) cast->release[i] = release_box(&cast->throw_rig[i],i);
    SetTextureFilter(cast->sheet.texture,TEXTURE_FILTER_BILINEAR);
    return true;
}

void cast_free(Cast *cast)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        rig_free(&cast->models[i]);
        if (cast->skin[i].id) UnloadTexture(cast->skin[i]);
    }
    rig_free(&cast->gary);
    rig_free(&cast->worker_walk);
    rig_free(&cast->worker_work);
    if (cast->worker_skin.id) UnloadTexture(cast->worker_skin);
    if (cast->gary_skin.id) UnloadTexture(cast->gary_skin);
    if (cast->gloves.id) UnloadTexture(cast->gloves);
    if (cast->wand.id) UnloadTexture(cast->wand);
    if (cast->money.id) UnloadTexture(cast->money);
    if (cast->camera.id) UnloadTexture(cast->camera);
    if (cast->bun.id) UnloadTexture(cast->bun);
    for (int i = 0; i < 2; ++i)
        if (cast->presents[i].id) UnloadTexture(cast->presents[i]);
    for (int i = 0; i < 2; ++i)
        if (cast->officer_heads[i].id) UnloadTexture(cast->officer_heads[i]);
    if (cast->headguard.id) UnloadTexture(cast->headguard);
    if (cast->clarinet.id) UnloadTexture(cast->clarinet);
    if (cast->mirror.id) UnloadTexture(cast->mirror);
    if (cast->drum.id) UnloadTexture(cast->drum);
    if (cast->drum_reverse.id) UnloadTexture(cast->drum_reverse);
    if (cast->pearl_reverse.id) UnloadTexture(cast->pearl_reverse);
    if (cast->sheet.id) UnloadRenderTexture(cast->sheet);
    rides_free(cast);
    winter_free(cast);
    snow_free(cast);
    if (cast->cutout.id) UnloadShader(cast->cutout);
    if (cast->resolve.id) UnloadShader(cast->resolve);
    if (cast->fur.id) UnloadShader(cast->fur);
}

// Keep a distance clock instead of restarting a cycle at every tile. Resting,
// blocked or selected walkers settle on both feet. Transfers never count as steps.
void animate_steps(Game *g, int ticks)
{
    for (int n = 0; n < ticks; ++n) {
        Vector2 before[RESIDENT_COUNT];
        for (int i = 0; i < RESIDENT_COUNT; ++i) before[i] = g->walkers[i].position;
        walk_steps_from(g,n,1);
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            Walker *w = &g->walkers[i];
            Gait *gait = &g->gait[i];
            Vector2 v = {w->position.x-before[i].x,w->position.y-before[i].y};
            float dist = hypotf(v.x,v.y);
            bool walking = dist > .0001f && dist < .25f && resident_outside(g,i);
            gait->step = walking ? v : (Vector2){0};
            gait->speed = walking ? dist*cast_info[i].frames_per_tile : 0;
            gait->distance = fmodf(gait->distance+gait->speed,2400);
            gait->weight = fminf(1,fmaxf(0,gait->weight+(walking ? .22f : -.16f)));
        }
        winter_step(&g->winter);
        snow_step(g);
    }
}

static int actor(const Cast *cast, int slot)
{
    return slot == ALLOWANCE_PEARL ? PEARL : slot == ALLOWANCE_KRABS ? KRABS :
           slot == CHEF_KING ? NEPTUNE : slot == CHEF_SPONGE ? SPONGEBOB :
           slot == PREVIEW_JOB ? cast->preview_actor :
           slot == PREVIEW_MUSIC ? SQUIDWARD : slot == PREVIEW_SANDY ? SANDY :
           slot == SCHOOL_TEACHER ? PUFF :
           slot == PREVIEW_SPONGE || slot == SCHOOL_DRIVER ? SPONGEBOB : slot;
}

static float mix(float a, float b, float t) { return a+(b-a)*t; }

static float pulse(float t, float peak, float before, float after)
{
    float u = fminf(1,fabsf(t-peak)/(t < peak ? before : after));
    return 1-u*u*(3-2*u);
}

static void blend(const RigData *r, RigMatrix *to, const RigMatrix *from, float t)
{
    for (int i = 0; i < r->bones; ++i)
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 4; ++x)
                to[i].m[y][x] = mix(to[i].m[y][x],from[i].m[y][x],t);
}

static Vector2 pivot(const RigMatrix *mat)
{
    return (Vector2){mat->m[0][3],mat->m[1][3]};
}

// A two-link elbow with a soft limit at full reach. Both the sleeve and
// the glove stay attached when the striking hand passes the reach limit.
static Vector2 elbow(Vector2 start, Vector2 target, double a, double b)
{
    double x = target.x-start.x, y = target.y-start.y;
    double d = hypot(x,y);
    if (d < .001) return (Vector2){start.x,start.y-a};
    double soft = .18*fmin(a,b), lo = fabs(a-b), hi = a+b, r = d;
    if (d > hi-soft) r = hi-soft*exp((hi-soft-d)/soft);
    if (d < lo+soft) r = lo+soft*exp((d-lo-soft)/soft);
    double u = .5*(r+(a-b)*(a+b)/r);
    double h = sqrt(fmax(0,(a-u)*(a+u)));
    return (Vector2){start.x+(x*u+y*h)/d,start.y+(y*u-x*h)/d};
}

// Rotate a world-space joint so its original child point maps onto the
// new child. A small axial stretch is preferable to a seam at the cuff.
static void aim(RigMatrix *m, Vector2 from, Vector2 to, Vector2 child)
{
    Vector2 root = pivot(m);
    float a = child.x-root.x, b = child.y-root.y;
    float x = to.x-from.x, y = to.y-from.y;
    float den = fmaxf(.001f,a*a+b*b);
    float dot = (a*x+b*y)/den, cross = (a*y-b*x)/den;
    float scale = fmaxf(.01f,hypotf(dot,cross));
    for (int j = 0; j < 3; ++j) {
        float u = m->m[0][j], v = m->m[1][j];
        float f = (a*u+b*v)/den*(scale-1);
        u += a*f;
        v += b*f;
        m->m[0][j] = (dot*u-cross*v)/scale;
        m->m[1][j] = (cross*u+dot*v)/scale;
    }
    m->m[0][3] = from.x;
    m->m[1][3] = from.y;
}

// Sandy's four-second combination: jumping chop, high guard, double
// strike, flip, landing. Give her partner a guard, feints and counters
// during the openings. The two actors share one 30 Hz match clock.
static void counter(const RigData *r, RigMatrix *pose, float t)
{
    rig_sample(r,IDLE,0,pose);
    RigMatrix guard[48];
    rig_sample(r,WALK,6,guard);
    float block = pulse(t,10,7,9)+pulse(t,40,9,8)+pulse(t,70,7,9)+pulse(t,105,6,6);
    float jab = pulse(t,25,5,7)+pulse(t,54,6,7)+pulse(t,94,5,6);
    float dip = pulse(t,20,5,5)+pulse(t,49,6,5)+pulse(t,87,6,7);
    float shift = .45f*jab-.39f*block-.18f*dip;
    for (int i = 0; i < r->bones; ++i) {
        RigMatrix *m = &pose[i];
        const char *name = r->names[i];
        float u = fminf(1,fmaxf(0,m->m[1][3]/2));
        m->m[0][3] += u*shift;
        m->m[1][3] += u*(.12f*sinf(t*PI/6)-.33f*dip+.18f*block-.19f*jab);
        if (strstr(name,"FOOT_R") || strstr(name,"TOE_R")) {
            m->m[0][3] += jab*.36f;
            m->m[1][3] += dip*.24f;
        }
    }
    for (int i = 0; i < 2; ++i) {
        int arm = rig_joint(r,i ? "BN_SHOULDER_R" : "BN_SHOULDER_L");
        int forearm = rig_joint(r,i ? "BN_ELBOW_R" : "BN_ELBOW_L");
        RigMatrix *upper = &pose[arm], *lower = &pose[forearm];
        // Use the straight walk arms for the solve, but keep the sockets
        // of the bobbing idle torso. Open the near shoulder into the guard.
        Vector2 shoulder = pivot(upper);
        if (!i) shoulder.x -= .24f;
        *upper = guard[arm];
        *lower = guard[forearm];
        Vector2 old = pivot(lower);
        Vector2 wrist = {old.x-lower->m[0][2],old.y-lower->m[1][2]};
        Vector2 hand = i ? (Vector2){shoulder.x+1.67f+.77f*jab,shoulder.y-.42f+.68f*block+.45f*jab} :
                           (Vector2){shoulder.x+1.07f+.21f*block-.46f*jab,shoulder.y-1.27f+.48f*block};
        Vector2 mid = elbow(shoulder,hand,1.32,1.15);
        aim(upper,shoulder,mid,old);
        aim(lower,mid,hand,wrist);
        // Both links must clear the idle body, including the near sleeve.
        upper->m[2][3] = i ? .24f : .45f;
        lower->m[2][3] = upper->m[2][3]+.05f;
    }
}

static bool leg(const char *name)
{
    return strstr(name,"THIGH") || strstr(name,"KNEE") || strstr(name,"FOOT") || strstr(name,"TOE");
}

static bool karate_pair(const Game *g)
{
    int phase = g->day.work[SANDY].phase;
    return phase == WORK_SPAR || phase == WORK_SPAR_GOING || phase == WORK_SPAR_READY ||
           (phase == WORK_IDLE && g->spar_preview);
}

// Keep Plankton's sideways bounds and high hops inside his click target.
// Apply the same translation to the drum and both sticks as to the body.
static void center_plankton(const RigData *r, RigMatrix *bones)
{
    Vector2 hip = pivot(&bones[rig_joint(r,"BN_HIP")]);
    for (int i = 0; i < r->bones; ++i) {
        bones[i].m[0][3] -= .9f*hip.x;
        bones[i].m[1][3] -= .82f*(hip.y-.55f);
    }
}

static bool at_lagoon(const Game *g)
{
    return g->panel == DESTINATION_PANEL && g->destination.map == LAGOON;
}

// The path follows the unbuildable strip around the front of the beach.
// Enter from behind the west parasol and retrace the same path on return.
// Use world coordinates and the saved clock, independent of camera or zoom.
float lagoon_position(const Game *g, bool *left, float *stride)
{
    LagoonTrip t = g->day.lagoon;
    float alpha = shore_reaction(g) ? 0 : g->clock.remainder;
    float time = t.phase == LAGOON_STROLL ? (LAGOON_TICKS-t.ticks+alpha)/SIM_HZ :
                 t.phase == LAGOON_RETURN ? (LAGOON_TICKS-t.departure)/(float)SIM_HZ : 0;
    int leg = (int)(time/15);
    float u = fmodf(time,15);
    float walk = fminf(1,fmaxf(0,(u-1)/13));
    float x = -360+640*((leg & 1) ? 1-walk : walk);
    if (t.phase == LAGOON_ARRIVING || t.phase == LAGOON_RETURN) {
        float on_sand = fmaxf(0,-lagoon_gate(g,t.visitor)/SHORE_STEPS);
        if (left) *left = t.phase == LAGOON_RETURN;
        if (stride) *stride = fminf(1,(1-on_sand)*12);
        return mix(-536,x,on_sand);
    }
    if (left) *left = (leg & 1) != 0;
    if (stride) *stride = t.phase == LAGOON_STROLL ? fminf(1,fminf(walk,1-walk)*32) : 0;
    return x;
}

// Aim the painted pincer openings or glove centers at the shaft, then
// return the shaft center in the same model space.
static Vector2 press(const RigData *r, RigMatrix *pose, bool sandy, float now)
{
    rig_sample(r,sandy ? IDLE : ACTION,sandy ? 0 : 24,pose);
    float cycle = (now+(sandy ? 4 : 0))*2*PI/72;
    float lift = .5f-.5f*cosf(cycle);
    float drive = lift*lift*(3-2*lift);
    float dip = (1-drive)*(sandy ? .34f : .52f);
    for (int i = 0; i < r->bones; ++i)
        pose[i].m[1][3] -= dip*fminf(1,fmaxf(0,(pose[i].m[1][3]-.7f)/2));

    Vector2 bar = {0,sandy ? mix(3.9f,8.12f,drive) : mix(5.85f,10.25f,drive)};
    for (int i = 0; i < 2; ++i) {
        int side = i ? 1 : -1;
        RigMatrix *upper = &pose[rig_joint(r,i ? "BN_SHOULDER_R" : "BN_SHOULDER_L")];
        RigMatrix *lower = &pose[rig_joint(r,i ? "BN_ELBOW_R" : "BN_ELBOW_L")];
        Vector2 root = pivot(upper), old = pivot(lower);
        Vector2 palm, grip = {side*SANDY_GRIP/cast_info[SANDY].scale,bar.y};
        if (sandy) {
            // The round sleeve caps extend past the elbow pivot.
            old.x += .27f*(old.x-root.x);
            old.y += .27f*(old.y-root.y);
            palm = (Vector2){old.x+(i ? .72f : -.21f),old.y-(i ? 1.08f : 1.22f)};
        } else {
            // Both claws use the same illustration. Their notches open
            // to screen right, so the two contact points are asymmetric.
            const RigVertex *claw = r->points+(i ? LARRY_CLAW : LARRY_LEFT_CLAW);
            Vector3 a = vertex(claw,pose), b = vertex(claw+3,pose), c = vertex(claw+4,pose);
            palm = (Vector2){.22f*a.x+.25f*b.x+.53f*c.x,.22f*a.y+.25f*b.y+.53f*c.y};
            grip.x = i ? 3.92f : -2.35f;
        }
        float flare = 4*drive*(1-drive);
        Vector2 mid = {side*(sandy ? 1.98f+.48f*flare : 2.8f+.56f*flare),
                       bar.y-(sandy ? 1.77f : 2.37f)};
        root.y += drive*(sandy ? .32f : .37f);
        aim(upper,root,mid,old);
        aim(lower,mid,grip,palm);
        lower->m[2][3] = .7f;
    }
    return bar;
}

// Translate the arm chain and its hand socket onto the planted idle pose.
static void hold_net(const RigData *r, int who, float now, RigMatrix *stance)
{
    RigMatrix hold[48];
    rig_sample(r,IDLE,who == PATRICK ? 36+sinf(now*.12f) : now,stance);
    rig_sample(r,ACTION,who == PATRICK ? 5 : 0,hold);
    int upper = rig_joint(r,"BN_SHOULDER_R"), lower = rig_joint(r,"BN_ELBOW_R");
    for (int j = 0; j < 3; ++j) {
        hold[lower].m[j][3] += stance[upper].m[j][3]-hold[upper].m[j][3];
        hold[upper].m[j][3] = stance[upper].m[j][3];
    }
    stance[upper] = hold[upper];
    stance[lower] = hold[lower];
}

// Zero outside a and d, one between b and c.
static float hold(float f, float a, float b, float c, float d)
{
    float u = fmaxf(0,fminf(1,fminf((f-a)/(b-a),(d-f)/(d-c))));
    return u*u*(3-2*u);
}

// In front of the Krusty Krab: up to the sign, down to the doorstep, up again
// with a scowl, then his notes with one more glance. Outside he adds the last line.
// The job panel repeats the first part.
static CriticPose critic_pose(const Game *g, int slot)
{
    bool preview = slot == PREVIEW_JOB;
    CriticVisit v = g->day.critic;
    CriticPose p = {0};
    if (preview ? g->panel != WORK_PANEL || !g->critic_preview :
        slot != GENE || !critic_busy(&g->day,GENE) || critic_walking(&g->day,GENE) ||
        g->walkers[GENE].phase != STROLL || enjoying_meal(g,GENE)) return p;
    if (preview) {
        v.phase = CRITIC_LOOKING;
        v.ticks = CRITIC_LOOK_TICKS-(int)(g->clock.ticks%CRITIC_LOOK_TICKS);
    }
    p.active = true;
    float f = -v.ticks+g->clock.remainder;
    if (v.phase == CRITIC_LOOKING) {
        f += CRITIC_LOOK_TICKS;
        p.up = hold(f,10,28,66,80)+hold(f,120,134,158,172)+.8f*hold(f,216,224,238,246);
        p.down = hold(f,72,88,114,128);
        p.notes = hold(f,162,180,284,298);
        // The pencil rests during the glance.
        p.lines = (fminf(28,fmaxf(0,f-184))+fminf(32,fmaxf(0,f-250)))/24;
        p.stern = f > 74 && f < 176;
    } else if (v.phase == CRITIC_LEAVING) {
        f += CRITIC_LEAVE_TICKS;
        p.notes = hold(f,DOOR_TICKS,DOOR_TICKS+12,76,89);
        p.lines = 3+fminf(44,fmaxf(0,f-30))/24;
    }
    return p;
}

// Reach for the board with a two-link arm, so the pencil stays on its line.
static void inspect(const RigData *r, RigMatrix *pose, CriticPose p)
{
    rig_critic(r,pose,p);
    if (p.notes <= 0) return;
    float scale = cast_info[GENE].scale;
    RigMatrix *upper = &pose[rig_joint(r,"BN_SHOULDER_L")], *lower = &pose[rig_joint(r,"BN_ELBOW_L")];
    Vector3 board = vertex(&r->points[GENE_FAR_FIN],pose), fin = vertex(&r->points[GENE_NEAR_FIN],pose);
    Vector2 root = pivot(upper), old = pivot(lower), tip = pencil_tip(p);
    // His fin closes around the lower half of the pencil.
    Vector2 grip = {mix(fin.x,board.x+(tip.x-1.5f)/scale,p.notes),
                    mix(fin.y,board.y-(tip.y-4.5f)/scale,p.notes)};
    Vector2 mid = elbow(root,grip,hypotf(old.x-root.x,old.y-root.y),hypotf(fin.x-old.x,fin.y-old.y));
    mid = (Vector2){mix(old.x,mid.x,p.notes),mix(old.y,mid.y,p.notes)};
    aim(upper,root,mid,old);
    aim(lower,mid,grip,(Vector2){fin.x,fin.y});
    lower->m[2][3] = mix(lower->m[2][3],2,p.notes);
}

static bool wand_ride(const Game *g)
{
    return bubble_rider(g,g->encounters.rider-1);
}

// The snow rig has the same body joints, followed by its own tiny prop.
static void snow_pose(const Game *g, int who, const RigData *r, const RigData *snow, RigMatrix *bones)
{
    const Thrower *t = &g->snowballs.throwers[who];
    float alpha = g->clock.remainder;
    rig_sample(r,IDLE,g->clock.ticks%36000+alpha+who*11,bones);
    // Center only the idle pose we ease into. Keep the snow clip's full leap.
    if (who == PLANKTON) center_plankton(r,bones);
    if (t->frame) {
        float frame = t->frame-1+alpha;
        RigMatrix take[48];
        rig_sample(snow,0,frame,take);
        float weight = hold(frame,-1,3,snow->clips[0].count-4,snow->clips[0].count);
        int prop = snow->bones-1;
        bones[prop] = take[prop];
        blend(snow,bones,take,weight);
        // A collapsed matrix on the next frame means release. Hold the full ball
        // for the last fraction of a tick instead of interpolating it to zero.
        if (t->frame == snow_release(who)+1)
            bones[prop] = snow->clips[0].frames[(t->frame-1)*snow->bones+prop];
        return;
    }
    rig_mood(g,who,r,bones);
    float duck = snow_duck(g,who);
    if (duck > 0) {
        RigMatrix crouch[48];
        rig_sample(snow,0,12,crouch);
        bones[snow->bones-1] = (RigMatrix){0};
        blend(snow,bones,crouch,duck);
    }
    float hit = t->struck ? t->struck+alpha : 0;
    float cheer = t->cheer ? t->cheer+alpha : 0;
    float roll = -.22f*pulse(hit,5,5,13)+.14f*sinf(hit*1.17f)*hold(hit,38,47,63,76);
    float hop = .48f*fabsf(sinf(cheer*PI/16))*hold(cheer,4,12,33,45);
    float c = cosf(roll), s = sinf(roll);
    for (int i = 0; i < r->bones; ++i) {
        RigMatrix *m = &bones[i];
        for (int j = 0; j < 4; ++j) {
            float x = m->m[0][j], y = m->m[1][j];
            m->m[0][j] = c*x+s*y;
            m->m[1][j] = c*y-s*x;
        }
        m->m[1][3] += hop;
    }
}

static bool perform(const Game *g, int slot, int who, const RigData *r, const Dress *dress,
                    const RigData *snow, RigMatrix *bones)
{
    if (snow) {
        snow_pose(g,who,r,snow,bones);
        return false;
    }
    float alpha = g->clock.remainder;
    float now = (float)(g->clock.ticks % 36000)+alpha;
    bool outside = g->day.work[who].phase == WORK_OUTSIDE || parading(g,who);
    if (slot == CHEF_KING || slot == CHEF_SPONGE) {
        float frame = chef_frame(g,who);
        rig_sample(r,IDLE,now,bones);
        rig_cook(r,bones,who,frame);
        return false;
    }
    if (slot == who && !at_lagoon(g) && lagoon_gate(g,who) > 0) {
        float gate = lagoon_gate(g,who)/SIGN_STEP;
        bool home = lagoon_busy(&g->day,who) && g->day.lagoon.phase == LAGOON_RETURN;
        float distance = home ? gate : 1-gate;
        rig_sample(r,WALK,g->gait[who].distance+distance*cast_info[who].frames_per_tile,bones);
        if (who == PLANKTON) center_plankton(r,bones);
        return false;
    }
    bool shore_meal = slot == who && lagoon_busy(&g->day,who) && shore_reaction(g);
    if (slot == who && at_lagoon(g) && lagoon_busy(&g->day,who) && !shore_meal) {
        float stride;
        bool left;
        float x = lagoon_position(g,&left,&stride);
        rig_sample(r,IDLE,now,bones);
        if (stride > 0) {
            RigMatrix walk[48];
            float steps = (left ? 280-x : x+536)/32;
            rig_sample(r,WALK,steps*cast_info[who].frames_per_tile,walk);
            blend(r,bones,walk,stride);
        }
        if (who == PLANKTON) center_plankton(r,bones);
        if (who == SQUIDWARD && g->day.lagoon.phase == LAGOON_STROLL) rig_mood(g,who,r,bones);
        return false;
    }
    bool island = slot == SPONGEBOB && who == SPONGEBOB && g->panel == DESTINATION_PANEL &&
                  g->destination.map == TICKI && tiki_busy(&g->day,who);
    if (island) {
        int phase = g->day.tiki.phase;
        if (phase == TIKI_ARRIVING || phase == TIKI_RETURN)
            rig_sample(r,WALK,now,bones);
        else if (phase == TIKI_EXPLORE)
            rig_sample(r,WALK,now*.65f,bones);
        else if (phase == TIKI_SING)
            rig_sample(r,ACTION,now*1.25f,bones);
        else rig_sample(r,IDLE,now,bones);
        return false;
    }
    if (who == SANDY && at_lagoon(g) && g->day.beach.kind == CONTEST && g->day.beach.travel > 0) {
        rig_sample(r,WALK,now,bones);
        return false;
    }
    if (who == LARRY && at_lagoon(g) && !shore_meal) {
        const BeachJob *job = &g->day.beach;
        int clip = IDLE;
        if (job->kind == LIFEGUARD || job->kind == CONTEST) {
            if (job->travel > 0) clip = WALK;
            else if (job->ticks > 0 && job->kind == CONTEST) clip = ACTION;
        }
        rig_sample(r,clip,now,bones);
        if (job->kind == LIFEGUARD && !job->travel && job->ticks > 0) {
            // Raise the far claw to carry the rope, leaving room for the
            // float to hang clear of both pincers and above the sand.
            RigMatrix *upper = &bones[rig_joint(r,"BN_SHOULDER_R")];
            RigMatrix *lower = &bones[rig_joint(r,"BN_ELBOW_R")];
            Vector2 old = pivot(lower);
            lower->m[0][3] += 2.04f;
            lower->m[1][3] += 2.7f;
            aim(upper,pivot(upper),pivot(lower),old);
        }
        return false;
    }
    if (slot == who && g->celebration_left[who]) {
        float frame = celebration_frame(g,who)/CELEBRATION_TICKS;
        if (who == SPONGEBOB || who == SANDY) {
            rig_sample(r,SPECIAL,frame*r->clips[SPECIAL].count,bones);
            return who == SANDY || g->day.work[SANDY].phase == WORK_SPAR;
        }
        if (who == LARRY || who == KRABS || who == NEPTUNE || who == PEARL || who == GENE || who == MAN_RAY) {
            rig_sample(r,ACTION,frame*(r->clips[ACTION].count-1),bones);
            if (who == KRABS && !meal_left(g,who)) {
                // His eyestalks make the two strokes of a dollar sign.
                // Keep the curved part readable in either direction.
                RigMatrix *mark = &bones[rig_joint(r,"Cash_BN_EYEMONEY")];
                for (int j = 0; j < 3; ++j) mark->m[0][j] *= -1;
            }
            return who == KRABS;
        }
        if (who == PLANKTON) {
            rig_sample(r,ACTION,celebration_frame(g,who),bones);
            center_plankton(r,bones);
            return true;
        }
        if (who == PATRICK) {
            // Rise through the open-arm part of Cheer and reverse it on
            // landing, before the original clip's flattened impact pose.
            rig_sample(r,SPECIAL,13*sinf(frame*PI),bones);
            return false;
        }
    }
    if (slot == who && g->receiving[who].left) {
        float frame = gift_frame(g,who);
        rig_sample(r,IDLE,now+who*11,bones);
        rig_receive(r,bones,who,frame,g->receiving[who].food == CAPSIZE);
        return false;
    }
    if (slot == who && g->meals[who].left && dress->meal) {
        // The clip moves the body. The joints of a clarinet or money come after them.
        rig_sample(r,IDLE,0,bones);
        rig_sample(dress->meal,0,meal_frame(g,who),bones);
        return false;
    }
    if (slot == who && g->meals[who].left && actor_eats_on_rig(who)) {
        int clip = who == SPONGEBOB || who == SQUILLIAM ? SPONGE_EAT : is_bot(who) ? BOT_EAT : SPECIAL;
        rig_sample(r,clip,meal_frame(g,who)*r->clips[clip].count/MEAL_TICKS,bones);
        return false;
    }
    if (is_bot(who)) {
        if (slot == PREVIEW_JOB && g->panel == LAB_PANEL) {
            // The prototype shares the minion rig, never the resident's job or mood.
            float t = fmodf(now,120);
            int clip = g->day.lab_ticks < 0 ? BOT_CHEER : IDLE;
            rig_sample(r,clip,now,bones);
            if (g->day.lab_ticks <= 0 || t >= r->clips[BOT_SHORT].count) return false;
            RigMatrix spark[48];
            rig_sample(r,BOT_SHORT,t,spark);
            blend(r,bones,spark,fminf(1,fminf(t,r->clips[BOT_SHORT].count-t)/4));
            return t >= 4 && t < r->clips[BOT_SHORT].count-4;
        }
        int frame = bot_performance_frame(g,who);
        if (slot == PREVIEW_JOB || frame >= 0) {
            int clip = who == BOT_RED ? BOT_DANCE : who == BOT_GREEN ? BOT_SHORT : BOT_FALL;
            float time = slot == PREVIEW_JOB ? now : frame+alpha;
            if (clip == BOT_SHORT) {
                // Ease the mismatched last two electrical poses back to
                // frame zero, including the wrap between the two sparks.
                float end = fmodf(time,r->clips[clip].count) - 27;
                if (end > 0) time += end*(1-end/3);
            }
            rig_sample(r,clip,time,bones);
            return r->body_triangles < r->triangles;
        }
    }
    if (who == PLANKTON && (outside || slot == PREVIEW_JOB)) {
        // March in place when blocked. Only a meal pauses the town beat.
        float frame = slot == PREVIEW_JOB ? (float)(g->clock.ticks % DRUM_CYCLE)+alpha :
                      g->drum_ticks+(enjoying_meal(g,who) ? 0 : alpha);
        rig_sample(r,ACTION,frame,bones);
        center_plankton(r,bones);
        return true;
    }
    if (who == SQUILLIAM && (outside || slot == PREVIEW_JOB)) {
        // Standing he strokes his brow, strolling he rests that hand on his
        // hip. The mirror stays in the other hand, so the two clips blend.
        Gait gait = g->gait[who];
        float weight = slot == PREVIEW_JOB ? 0 : gait.weight*gait.weight*(3-2*gait.weight);
        rig_sample(r,SPECIAL,now,bones);
        if (weight > 0) {
            // These steps are longer than those of his ordinary walk.
            RigMatrix walk[48];
            rig_sample(r,ACTION,(gait.distance+gait.speed*(alpha-1))*1.2f,walk);
            blend(r,bones,walk,weight);
        }
        return true;
    }
    if (slot == PREVIEW_JOB && who == GENE) {
        // A little double bow from the anticipation of his cheer. Keep the
        // critic on his mark even when the street actor is mid-somersault.
        rig_sample(r,IDLE,now,bones);
        CriticPose notes = critic_pose(g,slot);
        if (notes.active) {
            inspect(r,bones,notes);
            return false;
        }
        float t = fmodf(now,180);
        float nod = pulse(t,48,9,10)+.6f*pulse(t,67,7,9);
        if (nod > 0) {
            RigMatrix bow[48];
            rig_sample(r,ACTION,2,bow);
            blend(r,bones,bow,nod);
        }
        return false;
    }
    if (slot == PREVIEW_JOB && who == PATRICK) {
        // An outfit has no drawing of him with the rock over his head.
        rig_sample(r,SPECIAL,15+.4f*sinf(now*.085f),bones);
        return false;
    }
    if (slot == PREVIEW_JOB) {
        // Man Ray spreads his arms on his mark, even while the street
        // instance is eating, tossing his helmet or inside the Jail.
        rig_sample(r,who == MAN_RAY ? IDLE : WALK,now,bones);
        return false;
    }
    bool preview = slot >= RESIDENT_COUNT;
    bool pair = preview ? karate_pair(g) : g->day.work[SANDY].phase == WORK_SPAR;
    bool eating = enjoying_meal(g,SANDY) || enjoying_meal(g,SPONGEBOB);
    float t = fmodf(preview ? now : g->spar_ticks+(eating ? 0 : alpha),120);
    if (pair && (who == SANDY || who == SPONGEBOB)) {
        if (who == SANDY) rig_sample(r,SPECIAL,t,bones);
        else counter(r,bones,t);
        return true;
    }
    Gait gait = g->gait[who];
    float phase = gait.distance + gait.speed*(alpha-1);
    float weight = gait.weight*gait.weight*(3-2*gait.weight);
    if (who == SQUIDWARD && (outside || preview || g->clarinet_left)) {
        float phrase = preview ? now :
                       g->clarinet_left ? CLARINET_TICKS-g->clarinet_left+alpha :
                       g->parade_ticks+alpha;
        // The instrument, the blowing mouth and both sets of fingers were
        // animated together. Let the upper body play even at a standstill.
        rig_sample(r,ACTION,phrase*(4.f/3),bones);
        RigMatrix stance[48];
        rig_sample(r,IDLE,0,stance);
        if (!preview && !g->clarinet_left && weight > 0) {
            RigMatrix walk[48];
            rig_sample(r,WALK,phase,walk);
            blend(r,stance,walk,weight);
        }
        int hip = rig_joint(r,"BN_HIP");
        float dy = stance[hip].m[1][3]-bones[hip].m[1][3];
        for (int i = 0; i < r->bones; ++i) {
            if (leg(r->names[i])) bones[i] = stance[i];
            else bones[i].m[1][3] += dy;
            // Notes are keyed separately to the eight attacks in the mix.
            if (strstr(r->names[i],"HAND_NOTE")) bones[i] = (RigMatrix){0};
        }
        return true;
    }
    if (who == SANDY && (outside || preview)) {
        // Continue the arm combination when a neighbor blocks the route.
        // Blend the feet to a standing guard instead of holding a midair kick.
        rig_sample(r,ACTION,now,bones);
        if (!preview && weight < 1) {
            RigMatrix guard[48];
            rig_sample(r,SPECIAL,32+6*sinf(now*.17f),guard);
            blend(r,bones,guard,1-weight);
        }
        return true;
    }
    if (who == PATRICK && outside) {
        rig_sample(r,SPECIAL,15+.4f*sinf(g->lift_ticks*.085f),bones);
        return false;
    }
    if (slot == SPONGEBOB && wand_ride(g)) {
        float frame = (BUBBLE_TICKS-g->encounters.left+alpha)/BUBBLE_TICKS;
        rig_sample(r,SPECIAL,frame*r->clips[SPECIAL].count,bones);
        return false;
    }
    if (slot == PATRICK && net_mishap(g)) {
        hold_net(r,who,now,bones);
        rig_mood(g,who,r,bones);
        return false;
    }
    int trip = day_trip(&g->day,who);
    if (trip >= 0 && g->day.trips[trip].ticks > 0) {
        if (g->day.trips[trip].fields) {
            HuntingPose p = hunting_pose(g,trip,who);
            RigMatrix stance[48];
            rig_sample(r,ACTION,p.age*(who == PATRICK ? 24 : 30),bones);
            if (p.rest > 0) {
                hold_net(r,who,now,stance);
                blend(r,bones,stance,p.rest);
            }
            rig_hunt(r,bones,who,p);
        } else rig_sample(r,ACTION,phase,bones);
        return false;
    }
    // The cheer owns both the eyes and the mouth. Fade it out with the
    // standing pose, keeping the regular walk's blink at full stride.
    bool cheer = (who == PUFF || is_officer(who) || (is_bot(who) && !outside)) &&
                 g->moods[who].face == FACE_HAPPY && weight < 1 && !street_reaction(g,who) &&
                 !bubble_rider(g,who);
    if (cheer) rig_sample(r,is_bot(who) ? BOT_CHEER : ACTION,now,bones);
    else if (who == PATRICK && bubble_rider(g,who)) rig_sample(r,IDLE,36+sinf(now*.12f),bones);
    else rig_sample(r,IDLE,now+who*11,bones);
    if (weight > 0) {
        RigMatrix walk[48];
        // The extra rig stops at the last body joint. Leave any prop joints at rest.
        const RigData *stride = slot == who && dress->walk ? dress->walk : r;
        rig_sample(stride,WALK,phase,walk);
        blend(stride,bones,walk,weight);
        if (stride != r) return false; // The clip supplies his expression too.
    }
    if (who == PLANKTON) center_plankton(r,bones);
    CriticPose notes = critic_pose(g,slot);
    if (notes.active) inspect(r,bones,notes);
    else if (!outside && !cheer) rig_mood(g,who,r,bones);
    return false;
}

static Vector3 vertex(const RigVertex *v, const RigMatrix *pose)
{
    float out[3] = {0};
    for (int j = 0; j < 4; ++j) {
        const float *p = v->local[j];
        if (!p[3]) continue;
        for (int k = 0; k < 3; ++k) {
            const float *row = pose[v->joints[j]].m[k];
            out[k] += row[0]*p[0]+row[1]*p[1]+row[2]*p[2]+row[3]*p[3];
        }
    }
    return (Vector3){out[0],out[1],out[2]};
}

static void carry(const Game *g, int who, const RigData *r, RigMatrix *pose, int tip)
{
    // Both Bare meshes have a rigid near fin. Aim the painted tip, then
    // bring the fin in front of the prop without moving the far arm.
    RigMatrix *shoulder = &pose[rig_joint(r,"BN_SHOULDER_L")];
    Vector3 fin = vertex(&r->points[tip],pose);
    Vector2 target = pivot(&pose[rig_joint(r,"BN_HIP")]);
    Vector2 grip = carry_grip(g,who);
    target.x += grip.x/cast_info[who].scale;
    target.y -= grip.y/cast_info[who].scale;
    aim(shoulder,pivot(shoulder),target,(Vector2){fin.x,fin.y});
    shoulder->m[2][3] = 2;
}

// The fish have no elbow. Bow the fin's centerline toward the ground and turn
// each cross section with the curve, keeping the shoulder and grip fixed.
static void cradle(const RigData *r, Vector3 *points, const RigMatrix *pose, float x, float y,
                   int who, int tip, float curve)
{
    int arm = rig_joint(r,"BN_SHOULDER_L");
    Vector2 root = pivot(&pose[arm]);
    x += SS*cast_info[who].scale*root.x;
    y -= SS*cast_info[who].scale*(root.y-cast_info[who].floor);
    float dx = points[tip].x-x, dy = points[tip].y-y;
    float length = fmaxf(1,hypotf(dx,dy));
    dx /= length;
    dy /= length;
    for (int i = 0; i < r->vertices; ++i) {
        if (r->points[i].joints[0] != arm) continue;
        Vector3 *p = &points[i];
        float u = ((p->x-x)*dx+(p->y-y)*dy)/length;
        float v = (p->y-y)*dx-(p->x-x)*dy;
        float slope = curve*SS*(1-2*u)/length;
        float width = v/sqrtf(1+slope*slope);
        float bend = curve*SS*u*(1-u)+width-v;
        p->x -= dy*bend+dx*width*slope;
        p->y += dx*bend-dy*width*slope;
    }
}

static float ease(float f, float start, float end)
{
    float t = fminf(1,fmaxf(0,(f-start)/(end-start)));
    return t*t*(3-2*t);
}

// Eating brings the glove all the way to the grille. For lemonade lower
// the fist to the carton; the label and bent straw always face the reader.
static void man_ray_sip(const RigData *r, RigMatrix *pose, float f, bool left)
{
    float reach = ease(f,3,SIP_TICK)-ease(f,23,28);
    if (reach <= 0) return;
    RigMatrix *upper = &pose[rig_joint(r,"BN_SHOULDER_L")];
    RigMatrix *lower = &pose[rig_joint(r,"BN_ELBOW_L")];
    Vector2 lip = pivot(&pose[rig_joint(r,"BN_HEAD_MOUTH")]);
    Vector2 root = pivot(upper), old = pivot(lower), palm = {0};
    for (int i = 0; i < 4; ++i) {
        Vector3 p = vertex(r->points+RAY_GLOVE+i,pose);
        palm.x += .25f*p.x;
        palm.y += .25f*p.y;
    }
    Vector2 grip = {mix(palm.x,lip.x+(left ? .28f : -.78f),reach),
                    mix(palm.y,lip.y-1.26f,reach)};
    Vector2 mid = elbow(root,grip,1.55,2);
    mid.x = mix(old.x,mid.x,reach);
    mid.y = mix(old.y,mid.y,reach);
    aim(upper,root,mid,old);
    aim(lower,mid,grip,palm);
}

// The fish close one fin around the wrapper. SpongeBob and Mrs. Puff
// bend a two-link arm instead. Keep the gift behind the gripping fingers
// but in front of the torso, even when the actor is drawn mirrored.
static GiftProp receive(const RigData *r, RigMatrix *pose, int who, float f, bool perfume)
{
    bool bob = who == SPONGEBOB, puff = who == PUFF;
    float scale = cast_info[who].scale, floor = cast_info[who].floor;
    float reach = ease(f,0,GIFT_CATCH)-ease(f,77,GIFT_TICKS);
    float sniff = perfume ? ease(f,17,28)-ease(f,44,54) :
                  ease(f,18,29)-ease(f,46,54);
    float breathe = perfume ? pulse(f,SPRITZ_TICK+2,2,6) :
                    pulse(f,31,6,6)+pulse(f,44,6,6);
    float hug = pulse(f,53,6,5), lift = pulse(f,61,8,8), show = pulse(f,63,10,14);
    float extend = pulse(f,GIFT_CATCH,7,10);
    float angle = 14*extend+19*show-6*hug;
    float x = bob ? 31 : puff ? 24 : who == DAVE ? 24 : 22;
    float y = bob ? 25 : puff ? 38 : who == DAVE ? 32 : 30;
    if (perfume) {
        x += 5*sniff + 3*breathe;
        y += (puff ? 1 : 7)*sniff - 2*breathe;
        angle -= 6*sniff-10*breathe;
    } else {
        x += (bob ? -2 : 3)*sniff-breathe;
        y += (bob ? 1 : 2)*sniff+2*breathe;
        angle -= (bob ? 10 : -6)*sniff+4*breathe;
    }
    x += (bob ? 6 : 3)*extend-6*hug+(bob ? -1 : 1)*show;
    y += (bob ? 14 : 9)*lift + (bob ? 21 : 18)*show - 7*hug - 2*extend;
    Vector2 hand = {x/scale,floor+y/scale};
    int shoulder = rig_joint(r,bob || puff ? "BN_SHOULDER_R" : "BN_SHOULDER_L");
    RigMatrix *upper = &pose[shoulder];
    Vector2 root = pivot(upper);
    int tip = bob ? BOB_RIGHT : puff ? PUFF_FIN : fins[who];
    Vector3 v = vertex(&r->points[tip],pose);
    if (bob) {
        for (int i = 1; i < 4; ++i) {
            Vector3 p = vertex(&r->points[tip+i],pose);
            v.x += p.x;
            v.y += p.y;
        }
        v.x *= .25f;
        v.y *= .25f;
    }
    hand.x = mix(v.x,hand.x,reach);
    hand.y = mix(v.y,hand.y,reach);
    if (bob || puff) {
        RigMatrix *lower = &pose[rig_joint(r,"BN_ELBOW_R")];
        Vector2 old = pivot(lower);
        Vector2 mid = elbow(root,hand,bob ? 1.32 : .84,bob ? 1.17 : 1.04);
        mid.x = mix(old.x,mid.x,reach);
        mid.y = mix(old.y,mid.y,reach);
        aim(upper,root,mid,old);
        aim(lower,mid,hand,(Vector2){v.x,v.y});
        lower->m[2][3] = mix(lower->m[2][3],2,reach);
    } else {
        aim(upper,root,hand,(Vector2){v.x,v.y});
    }
    upper->m[2][3] = mix(upper->m[2][3],bob || puff ? .52f : 2,reach);
    return (GiftProp){{hand.x*scale,(floor-hand.y)*scale},angle,
                      (perfume ? 27 : 34)*(1-ease(f,72,83)),.77f};
}

static void present_gift(Texture2D tex, GiftProp p, float x, float y)
{
    if (p.size < .2f) return;
    float c = cosf(p.angle*DEG2RAD), s = sinf(p.angle*DEG2RAD);
    rlCheckRenderBatchLimit(4);
    rlSetTexture(tex.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    for (int i = 0; i < 4; ++i) {
        float u = i >= 2, v = i == 1 || i == 2;
        float dx = (u-.5f)*p.size, dy = (v-p.handle)*p.size;
        rlTexCoord2f(u,v);
        rlVertex3f(x+SS*(p.grip.x+dx*c-dy*s),y+SS*(p.grip.y+dx*s+dy*c),-.398f);
    }
    rlEnd();
    rlSetTexture(0);
}

static void triangles(const RigData *r, const Vector3 *points, int first, int end,
                      Texture2D texture, bool red)
{
    int n = (end-first)*3;
    rlCheckRenderBatchLimit(n);
    rlSetTexture(texture.id);
    rlBegin(RL_TRIANGLES);
    rlColor4ub(red ? 0 : 255,255,255,255);
    for (int i = 3*first; i < 3*end; ++i) {
        int j = r->indices[i];
        const RigVertex *v = &r->points[j];
        rlTexCoord2f(v->uv[0],v->uv[1]);
        rlVertex3f(points[j].x,points[j].y,points[j].z);
    }
    rlEnd();
    rlSetTexture(0);
}

// SpongeBob's head shares the body plane. The padded crown is painted at
// twice the skin resolution with 33 px of left and 42 px of top overhang
// in the original atlas. Sample the posed plane, not a screen-space box.
static void headguard(Texture2D pad, const Vector3 *points)
{
    Vector3 o = points[BOB_CROWN], right = points[BOB_CROWN_SIDE], down = points[BOB_HEM];
    static const Vector2 uv[] = {{0,0},{1,0},{1,1},{0,1}};
    rlCheckRenderBatchLimit(4);
    rlSetTexture(pad.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    for (int i = 0; i < 4; ++i) {
        float u = (uv[i].x*210-33)/151.08032f;
        float v = (uv[i].y*130-42)/155.49635f;
        rlTexCoord2f(uv[i].x,uv[i].y);
        rlVertex3f(o.x+u*(right.x-o.x)+v*(down.x-o.x),
                   o.y+u*(right.y-o.y)+v*(down.y-o.y),
                   o.z+u*(right.z-o.z)+v*(down.z-o.z)+.006f);
    }
    rlEnd();
    rlSetTexture(0);
}

// The uniform and stride are from PoliceFish_S. Each officer wears a
// different set of drawings in the animated head's local Y/Z plane.
static Vector2 officer_point(const RigMatrix *head, float x, float y)
{
    float u = (111-x)/74, v = (290-y)/74;
    return (Vector2){head->m[0][3]+u*head->m[0][1]+v*head->m[0][2],
                     head->m[1][3]+u*head->m[1][1]+v*head->m[1][2]};
}

static void officer_head(Cast *cast, const Game *g, int who, const RigMatrix *head,
                         float x, float y, float scale, float width)
{
    int face = g->moods[who].face;
    if (g->meals[who].left) {
        float frame = meal_frame(g,who);
        face = (frame >= 4 && frame < 12) || (frame >= 16 && frame < 23) ? 5 : FACE_HAPPY;
    } else if (g->police_grin) {
        // A left-facing pose mirrors the whole card. Aim the eyes in local
        // space so they follow Patrick as he crosses behind the walker.
        Vector2 p = g->walkers[PATRICK].position, q = g->walkers[who].position;
        bool left = p.x-p.y < q.x-q.y;
        face = left == g->walkers[who].left ? 6 : 7;
    } else if ((g->clock.ticks+31*(who+1))%(109+who*7) < 3) face = 4;
    static const Vector2 uv[] = {{0,0},{1,0},{1,1},{0,1}};
    rlCheckRenderBatchLimit(4);
    rlSetTexture(cast->officer_heads[who-OFFICER_TALL].id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    for (int i = 0; i < 4; ++i) {
        Vector2 p = officer_point(head,256*uv[i].x,320*uv[i].y);
        rlTexCoord2f((face%4+uv[i].x)/4,(face/4+uv[i].y)/2);
        rlVertex3f(x+scale*SS*width*p.x,y-scale*SS*(p.y-cast_info[who].floor),-.48f);
    }
    rlEnd();
    rlSetTexture(0);
}

// Patrick opens into a five-point star in his supplied cheer. Travel
// across the hand tips in that pose, then land on the waiting foot mark.
static void cartwheel(Vector3 *points, int count, float x, float y, float frame, float tall)
{
    float u = fmaxf(0,fminf(1,(frame-8)/36));
    float angle = 2*PI*u*u*(3-2*u)-.21f*pulse(frame,6,6,5)+.17f*pulse(frame,46,5,8);
    float c = cosf(angle), s = sinf(angle);
    float squash = .15f*(pulse(frame,6,6,4)+pulse(frame,45,4,8));
    float shift = -12*SS*sinf(2*PI*u);
    float floor = -INFINITY, top = INFINITY;
    for (int i = 0; i < count; ++i) {
        float dx = points[i].x-x, dy = points[i].y-y+39*SS;
        points[i].x = x+shift+(dx*c-dy*s)*(1+squash*.6f);
        points[i].y = (dx*s+dy*c)*(1-squash);
        floor = fmaxf(floor,points[i].y);
        top = fminf(top,points[i].y);
    }
    float hop = SS*(9*pulse(frame,17,7,5)+11*pulse(frame,27,6,6)+7*pulse(frame,37,5,6));
    // The full stretch of the cheer is taller than one cast cell. Keep
    // the flipped star clear of the neighbour above, including the hop.
    float scale = fminf(1,SS*tall/fmaxf(1,floor-top));
    float left = 0, right = 0;
    for (int i = 0; i < count; ++i) {
        points[i].x = x+scale*(points[i].x-x);
        points[i].y = y+scale*(points[i].y-floor)-hop;
        left = fminf(left,points[i].x-x);
        right = fmaxf(right,points[i].x-x);
    }
    // On his side a star on the head reaches for the next cell. Roll a bit further back.
    float over = fmaxf(0,right-70*SS)-fmaxf(0,-left-70*SS);
    if (over != 0) for (int i = 0; i < count; ++i) points[i].x -= over;
}

// Both faces have a painted smile. Seat the speech drawings on the moving
// head plane, behind the nose and in front of the resting mouth.
static void face_vertex(const RigMatrix *head, float x, float y, float scale,
                        float across, float up, float depth)
{
    float u = head->m[0][3]-across*head->m[0][1]+up*head->m[0][2];
    float v = head->m[1][3]-across*head->m[1][1]+up*head->m[1][2];
    rlVertex3f(x+scale*u,y-scale*v,-.5f+.09f*(head->m[2][3]-depth));
}

static void krabs_speech(Texture2D sheet, const RigMatrix *head, float x, float y,
                         float scale, AllowanceFace face)
{
    if (!face.grin && face.open < .21f) return;
    // Alternate the laugh with a toothy grin. The small rounded vowel
    // doubles as his gasp. All three are on MrKrabs_Prop.
    Rectangle src = face.open > .62f ? (Rectangle){186,115,50,28} :
                    face.grin ? (Rectangle){188,82,50,24} : (Rectangle){185,182,50,26};
    rlSetTexture(sheet.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    for (int i = 0; i < 4; ++i) {
        float u = i >= 2, v = i == 1 || i == 2;
        rlTexCoord2f((src.x+u*src.width)/sheet.width,(src.y+v*src.height)/sheet.height);
        face_vertex(head,x,y,scale,.87f-1.42f*u,.73f-v*(.57f+.14f*face.open),.061f);
    }
    rlEnd();
    rlSetTexture(0);
}

static void pearl_face(const Cast *cast, const RigMatrix *head, const RigMatrix *eye,
                       float x, float y, float scale, AllowanceFace face)
{
    // The iris is painted into her eye. Mask its old position with the
    // white of that card, then shift the blue disc as she follows the coin.
    bool glance = face.look_down > .01f && eye->m[2][3] > head->m[2][3];
    if (!glance && face.open < .12f) return;
    EndShaderMode();
    if (glance) {
        rlBegin(RL_TRIANGLES);
        for (int iris = 0; iris < 2; ++iris) {
            float radius = iris ? .224f : .261f;
            float dy = iris ? -.16f*face.look_down : 0;
            if (iris) rlColor4ub(5,84,184,255);
            else rlColor4ub(255,255,255,255);
            for (int i = 0; i < 16; ++i) {
                face_vertex(eye,x,y,scale,.144f,dy,.48f-iris*.01f);
                for (int j = 0; j < 2; ++j) {
                    float angle = (i+j)*PI/8;
                    face_vertex(eye,x,y,scale,.144f+radius*cosf(angle),dy+radius*sinf(angle),.48f-iris*.01f);
                }
            }
        }
        rlEnd();
    }
    // Pearl's lip is the curve under her snout. Open a crescent along that
    // seam, keeping its corners fixed and the pink tongue on the lower jaw.
    rlBegin(RL_QUADS);
    for (int i = 0; i < 12 && face.open >= .12f; ++i) {
        for (int tongue = 0; tongue < 2; ++tongue) {
            if (tongue) rlColor4ub(241,105,121,255);
            else rlColor4ub(78,33,54,255);
            for (int j = 0; j < 4; ++j) {
                float t = (i+(j >= 2))/12.f;
                bool lower = j == 1 || j == 2;
                float top = .67f-.72f*t+.42f*t*t;
                float gap = 4*t*(1-t)*face.open;
                float lip = lower ? -.43f : .08f;
                if (tongue) {
                    float u = (t-.58f)*3;
                    lip = -.38f+(lower ? 0 : .19f*fmaxf(0,1-u*u));
                }
                face_vertex(head,x,y,scale,-.35f+1.50f*t,top+lip*gap,.44f-tongue*.01f);
            }
        }
    }
    rlEnd();
    BeginShaderMode(cast->cutout);
}

// On the town skin the mouth is tucked inside the moustache. The curved
// line below it is the chin. Register the two 128x256 portrait details at
// the same lip point as the food, allowing for the tilt of the portrait.
static const Vector2 gene_lip = {.05f,.60f};
static void gene_face(const Art *art, const Game *g, const RigMatrix *head, CriticPose notes,
                      float x, float y, float scale)
{
    Face face = g->moods[GENE].face;
    if (notes.active) face = notes.stern ? FACE_ANNOYED : FACE_NORMAL;
    else if (g->meals[GENE].left) {
        float f = meal_frame(g,GENE);
        bool sip = recipe_drink(g->meals[GENE].food);
        bool open = sip ? f >= 3 && f < 28 : (f >= 2 && f < 7) || (f >= 14 && f < 20);
        face = open ? FACE_HAPPY : FACE_NORMAL;
    } else if (g->celebration_left[GENE]) face = FACE_HAPPY;
    if (face != FACE_HAPPY && face != FACE_ANNOYED) return;
    Texture2D portrait = art->expressions[GENE][face-1];
    Rectangle src = face == FACE_HAPPY ? (Rectangle){69,67,21,20} : (Rectangle){51,31,44,30};
    rlCheckRenderBatchLimit(4);
    rlSetTexture(portrait.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    for (int i = 0; i < 4; ++i) {
        float u = src.x+(i >= 2)*src.width, v = src.y+(i == 1 || i == 2)*src.height;
        rlTexCoord2f(u/portrait.width,v/portrait.height);
        float dx = u-79.5f, dy = v-77.5f;
        face_vertex(head,x,y,scale,gene_lip.x+.020f*dx-.0011f*dy,
                    gene_lip.y-.0013f*dx-.026f*dy,-.20f);
    }
    rlEnd();
    rlSetTexture(0);
}

// On the skin of his Santa suit a second beard has the place of Squidward's
// grin. Take it out whenever the pose shows that drawing.
static bool shave(const RigData *r, RigMatrix *pose)
{
    RigMatrix *mouth = &pose[rig_joint(r,"BN_MOUTH_HAPPY")];
    if (mouth->m[2][3] <= pose[rig_joint(r,"BN_HEAD")].m[2][3]-.1f) return false;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) mouth->m[i][j] = 0;
    return true;
}

// The grin from the portrait goes between the beard and the nose instead.
static void santa_grin(Texture2D grin, const RigMatrix *head, float x, float y, float scale)
{
    rlCheckRenderBatchLimit(4);
    rlSetTexture(grin.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    for (int i = 0; i < 4; ++i) {
        float u = i >= 2, v = i == 1 || i == 2;
        rlTexCoord2f(u,v);
        face_vertex(head,x,y,scale,1.16f*u-.79f,.17f-.66f*v,-.024f);
    }
    rlEnd();
    rlSetTexture(0);
}

// The mask has one pair of eyes and one red grille. Turn the grille over
// for the portrait's scowl. On a blink the clip retracts the eyes into a
// blank helmet, so flatten them into slits on the surface instead.
static void man_ray_face(const RigData *r, RigMatrix *pose, Face face)
{
    const RigMatrix *head = &pose[rig_joint(r,"BN_HEAD_HEAD")];
    RigMatrix *eyes = &pose[rig_joint(r,"BN_HEAD_EYES")];
    RigMatrix *mouth = &pose[rig_joint(r,"BN_HEAD_MOUTH")];
    bool happy = face == FACE_HAPPY, curious = face == FACE_CURIOUS, scowl = face == FACE_ANNOYED;
    bool blink = eyes->m[2][3] < head->m[2][3]+.10f;
    if (blink) eyes->m[2][3] = head->m[2][3]+.16f;
    for (int i = 0; i < 2; ++i) {
        float up = eyes->m[i][2];
        eyes->m[i][3] += up*(curious ? .12f : happy ? .05f : -.06f*scowl);
        if (curious) eyes->m[i][1] += .22f*up;
        eyes->m[i][2] *= blink ? .18f : curious ? 1.18f : scowl ? .72f : 1;
        mouth->m[i][1] *= happy ? 1.12f : curious ? .64f : 1;
        mouth->m[i][2] *= scowl ? -1 : happy ? 1.26f : curious ? .8f : 1;
    }
}

// Only the triangles drawn for this part. Unused props on the same rig can
// stay at ground level through the entire jump.
static Rectangle part_bounds(const RigData *r, const Vector3 *points, int first, int end, float x, float y)
{
    float left = INFINITY, right = -INFINITY, top = INFINITY, bottom = -INFINITY;
    for (int i = 3*first; i < 3*end; ++i) {
        Vector3 p = points[r->indices[i]];
        left = fminf(left,p.x);
        right = fmaxf(right,p.x);
        top = fminf(top,p.y);
        bottom = fmaxf(bottom,p.y);
    }
    return (Rectangle){(left-x)/SS,(top-y)/SS,(right-left)/SS,(bottom-top)/SS};
}

static void render_slot(const Art *art, const Game *g, int slot)
{
    Cast *cast = art->cast;
    int who = actor(cast,slot);
    const RigData *r = &cast->models[is_bot(who) ? BOT_RED : is_officer(who) ? OFFICER_TALL : who];
    Dress dress = resident_dress(art,g,who);
    RigMatrix pose[48];
    const BeachJob *job = &g->day.beach;
    bool lifting = (slot == LARRY || slot == SANDY) && at_lagoon(g) && job->kind == CONTEST &&
                   !job->travel && job->ticks > 0 && day_built(&g->day,GYM_LOT);
    bool props = false;
    bool talk = slot == ALLOWANCE_PEARL || slot == ALLOWANCE_KRABS;
    AllowanceFace face = {0};
    Vector2 bar = {0};
    const RigData *snow = slot == who && snow_busy(g,who) ? &cast->throw_rig[who] : NULL;
    if (lifting) bar = press(r,pose,who == SANDY,g->clock.ticks%36000+g->clock.remainder);
    else if (talk) face = rig_allowance(r,pose,who,g->allowance_line,allowance_frame(g));
    else props = perform(g,slot,who,r,&dress,snow,pose);
    // The head guard takes the place of a hat.
    if (props && who == SPONGEBOB && dress.hat) dress.vertices = 0;
    bool grin = dress.grin.id && shave(r,pose);
    if (who == MAN_RAY) {
        if (slot == PREVIEW_JOB) man_ray_face(r,pose,FACE_NORMAL);
        else if (g->meals[who].left && recipe_drink(g->meals[who].food))
            man_ray_sip(r,pose,meal_frame(g,who),meal_left(g,who));
        else if (!enjoying_meal(g,who) && !street_reaction(g,who) && !bubble_rider(g,who))
            man_ray_face(r,pose,g->moods[who].face);
    }
    if (slot == PEARL && enjoying_meal(g,who)) {
        // The performance clips hang both arms at her sides. Ease out of
        // the hands-on-hips stance for the reach and back after the split.
        float rest = g->meals[who].left ? (1-g->gait[who].weight)*(1-ease(meal_frame(g,who),0,3)) :
                     ease(celebration_frame(g,who),CELEBRATION_TICKS-4,CELEBRATION_TICKS);
        if (rest > 0) {
            RigMatrix idle[48];
            rig_sample(r,IDLE,g->clock.ticks%36000+g->clock.remainder+who*11,idle);
            rig_mood(g,who,r,idle);
            blend(r,pose,idle,rest);
        }
    }
    bool receiving = slot == who && g->receiving[who].left;
    if (receiving)
        cast->gift[who] = receive(r,pose,who,gift_frame(g,who),g->receiving[who].food == CAPSIZE);
    bool carrying = (who == DAVE || who == JUDY) && (slot == PREVIEW_JOB ||
                    (g->day.work[who].phase == WORK_OUTSIDE && !reacting(g,who)));
    int fin = fins[who];
    if (carrying) carry(g,who,r,pose,fin);
    float scale = cast_info[who].scale, floor = cast_info[who].floor;
    // The low marching stance leaves room for a full 52 px silhouette.
    if (who == PLANKTON && props) scale = 12.5f;
    int cell = sheet_cell(slot);
    float center = (cell%COLS*CELL+CELL*.5f)*SS;
    float x = center, y = (cell/COLS*CELL+BASE)*SS;
    if (slot == who) {
        // Plankton reaches 122 px high; Patrick's star swings out to x=84.
        // Keep the entire take and undo the sheet offset in draw_cell().
        Vector2 offset = {snow && who == PATRICK && dress.vertices ? -14 : 0,
                          snow && who == PLANKTON ? 8 : 0};
        cast->snow_offset[who] = offset;
        x += SS*offset.x;
        y += SS*offset.y;
    }
    float width = who == OFFICER_SHORT ? 1.24f : 1;
    if (is_officer(who)) x += .25f*SS*scale;
    if (slot == PREVIEW_JOB && who == MAN_RAY) {
        // Center the uneven arm spread inside both the lineup frame and
        // the round job preview, keeping the boots on the same mark.
        width = .9f;
        x += 5*SS;
    } else if (slot == PREVIEW_JOB && is_bot(who)) {
        // Frame the full motion in the round preview. The fall and smoke
        // travel much farther right than the other performances.
        scale = g->panel == LAB_PANEL ? (g->day.lab_ticks < 0 ? 10 : 11) :
                who == BOT_BLUE ? 3.5f : 4.6f;
        x += SS*scale*(who == BOT_BLUE ? -3.6f : 1);
        y -= SS*(who == BOT_BLUE ? 7 : 2);
    } else if (is_bot(who) && props) {
        // The fall rolls four model units off the source mark. Keep the
        // moving casing over its street shadow and within its pick area,
        // carrying the effect rig along with it. Retain the airborne arc.
        float shift = pose[rig_joint(r,"BN_BODY")].m[0][3];
        x -= SS*scale*(shift - 1.2f*tanhf(shift/1.2f));
    }
    // The clips were drawn on level ground. Tilt the path of the ankles
    // toward the far or near end of the isometric tile. Fade the correction
    // up the shin so it doesn't roll the shoulders or shear the face.
    bool walking = !snow && !receiving && slot < RESIDENT_COUNT && g->panel != DESTINATION_PANEL &&
                   !((who == SPONGEBOB || who == PEARL || who == GENE || who == MAN_RAY || dress.meal) &&
                     g->meals[who].left) &&
                   !(is_bot(who) && (props || g->meals[who].left)) &&
                   !((who == SANDY || who == SPONGEBOB) && g->day.work[SANDY].phase == WORK_SPAR);
    float slope = walking ? (g->walkers[who].uphill ? .26f : -.26f)*g->gait[who].weight : 0;
    // The SpongeBob export appends both mitts after the body mesh.
    int mitt = props && who == SPONGEBOB && r->body_triangles < r->triangles ?
               r->indices[3*r->body_triangles] : r->vertices;
    // What an outfit adds to the body hangs on the same joints and goes through
    // the same steps, after the points of the resident's own model.
    int count = r->vertices+dress.vertices;
    Vector3 points[2048];
    for (int i = 0; i < count; ++i) {
        bool part = i >= r->vertices;
        const RigVertex *v = part ? &dress.rig->points[dress.vertex+i-r->vertices] : &r->points[i];
        Vector3 p = vertex(v,pose);
        if (slot == ALLOWANCE_KRABS && (i < 4 || (i >= 12 && i < 16))) {
            // Pupil quads share the eye stalk bone. Look directly at Pearl,
            // glancing down only when a coin crosses the counter.
            const RigMatrix *eye = &pose[r->points[i].joints[0]];
            float up = .2f-.9f*face.look_down;
            p.x += up*eye->m[0][2]-.07f*eye->m[0][1];
            p.y += up*eye->m[1][2]-.07f*eye->m[1][1];
        }
        if (i >= mitt && !part && strncmp(r->names[r->points[i].joints[0]],"Wand_",5)) {
            // Fit the pads around the palm, leaving the elbow exposed.
            // Their bind-space length runs from -.42 to -2.21 on Z.
            const RigMatrix *m = &pose[r->points[i].joints[0]];
            p.x = mix(m->m[0][3]-1.5f*m->m[0][2],p.x,.84f);
            p.y = mix(m->m[1][3]-1.5f*m->m[1][2],p.y,.84f);
        }
        float u = fminf(1,fmaxf(0,who == PLANKTON ? 1-2*p.y : (2.2f-p.y)*.55f));
        p.y += slope*p.x*u*u*(3-2*u);
        points[i] = (Vector3){x+scale*SS*width*p.x,y-scale*SS*(p.y-floor),-.5f+.09f*p.z};
    }
    if (carrying && who == JUDY) cradle(r,points,pose,x,y,who,fin,25);
    if (receiving && fins[who]) {
        float f = gift_frame(g,who);
        cradle(r,points,pose,x,y,who,fin,26*(ease(f,0,10)-ease(f,77,GIFT_TICKS)));
    }
    if (lifting && who == SANDY) {
        // The contest bar supplies closed grips in place of the idle mitts.
        for (int i = 1; i < 4; ++i) {
            points[SANDY_LEFT+i] = points[SANDY_LEFT];
            points[SANDY_RIGHT+i] = points[SANDY_RIGHT];
        }
    }
    if (slot == SPONGEBOB && g->meals[who].left) {
        // Follow the deformed drawing rather than the body pivot as he chews.
        Vector2 mouth = {0};
        for (int i = 0; i < 4; ++i) {
            mouth.x += points[BOB_MOUTH+i].x-x;
            mouth.y += points[BOB_MOUTH+i].y-y;
        }
        float unit = 4*SS*cast_info[who].height;
        cast->sponge_mouth = (Vector2){mouth.x/unit,mouth.y/unit};
    } else if (slot == who && g->meals[who].left && dress.meal) {
        // The lips in head space, measured on the supplied clips.
        static const Vector2 lips[OUTFIT_WEARERS] = {
            [KRABS] = {.16f,.45f}, [PATRICK] = {.46f,.18f}, [SQUIDWARD] = {.08f,-.13f}
        };
        const RigMatrix *head = &pose[rig_joint(r,"BN_HEAD")];
        Vector2 lip = lips[who];
        float unit = scale/cast_info[who].height;
        cast->dressed_mouth[who] = (Vector2){
            unit*(head->m[0][3]+lip.y*head->m[0][2]-lip.x*head->m[0][1]),
            unit*(floor-head->m[1][3]-lip.y*head->m[1][2]+lip.x*head->m[1][1])};
    }
    if (is_bot(who) && slot == who) {
        // Use the casing and legs, never the transient sparks or smoke, for
        // picking. Lift only sunk poses; preserve jumps in the source clip.
        float left = INFINITY, right = -INFINITY, top = INFINITY, bottom = -INFINITY;
        for (int i = 0; i < 3*r->body_triangles; ++i) {
            Vector3 p = points[r->indices[i]];
            left = fminf(left,p.x);
            right = fmaxf(right,p.x);
            top = fminf(top,p.y);
            bottom = fmaxf(bottom,p.y);
        }
        float sink = fmaxf(0,bottom-y);
        for (int i = 0; i < r->vertices; ++i) points[i].y -= sink;
        float unit = SS*cast_info[who].height;
        cast->bot_bounds[who-BOT_RED] = (Rectangle){(left-center)/unit,(top-sink-y)/unit,
                                                   (right-left)/unit,(bottom-top)/unit};
        y -= sink;
    }
    bool blowing = !receiving && slot == SPONGEBOB && (g->celebration_left[SPONGEBOB] || wand_ride(g));
    if (who == SPONGEBOB && (props || blowing)) {
        // The wand includes a gripping hand. During sparring, the pads
        // replace both hand quads, but leave the wand itself in place.
        for (int v = 1; v < 4; ++v) {
            if (props) points[BOB_LEFT+v] = points[BOB_LEFT];
            points[BOB_RIGHT+v] = points[BOB_RIGHT];
        }
    }
    int anchor = rig_joint(r,is_bot(who) ? "BN_BODY" : who == PUFF ? "BN_MOUTH_EAT" :
                           who == LARRY || who == PEARL || who == GENE || who == SQUILLIAM ? "BN_HEAD" :
                           who == SQUIDWARD ? "BN_HAND_CLARINET" :
                           who == SPONGEBOB || who == PATRICK ? "BN_ELBOW_R" : "BN_HIP");
    Vector2 joint = pivot(&pose[anchor >= 0 ? anchor : 0]);
    if (is_officer(who)) {
        joint = officer_point(&pose[rig_joint(r,"BN_HEAD")],183,232);
        joint.x = joint.x*width+.25f;
    } else if (lifting) joint = bar;
    else if (is_bot(who)) {
        // Center of the near toast slot, in the casing's local coordinates.
        const RigMatrix *body = &pose[anchor];
        joint.x += .26f*body->m[0][0]+1.52f*body->m[0][1];
        joint.y += .26f*body->m[1][0]+1.52f*body->m[1][1];
    }
    else if (who == LARRY) {
        // The toothy grin is painted just above the head pivot.
        joint.x += .17f;
        joint.y += .4f;
    } else if (who == PEARL || who == GENE) {
        // Both mouths are painted on the head. Follow the moving drawing
        // in head space, where the fins meet on each bite.
        const RigMatrix *head = &pose[anchor];
        Vector2 lip = who == GENE ? gene_lip : (Vector2){1.1f,.4f};
        joint.x += lip.y*head->m[0][2]-lip.x*head->m[0][1];
        joint.y += lip.y*head->m[1][2]-lip.x*head->m[1][1];
    }
    if (slot == PATRICK && g->celebration_left[PATRICK]) {
        cartwheel(points,count,x,y,celebration_frame(g,PATRICK),dress.vertices ? 107 : 100);
    } else if (who == PATRICK && (slot == PREVIEW_JOB || g->day.work[PATRICK].phase == WORK_OUTSIDE)) {
        // The cheer is airborne in the source clip. Pin the ends of the
        // star's legs to the sand, then map both tips to the moving rim.
        float bottom = points[STAR_KNEE].y;
        for (int v = STAR_KNEE; v <= STAR_SHIN; ++v) bottom = fmaxf(bottom,points[v].y);
        float top = (points[STAR_RIGHT].y+points[STAR_LEFT].y)*.5f;
        float height = SS*(slot == PREVIEW_JOB ? 76 : fmaxf(1,rock_lift(g)+1));
        float squash = height/fmaxf(1,bottom-top);
        int left = rig_joint(r,"BN_ELBOW_L"), right = rig_joint(r,"BN_ELBOW_R");
        for (int v = 0; v < count; ++v) {
            points[v].y = y-(bottom-points[v].y)*squash;
            points[v].x = x+(points[v].x-x)*(1.12f+.2f*(1-squash));
            if (v >= r->vertices) continue;
            // The clean stone curves up toward its sides. Reach the two
            // tips a little higher there without raising the torso or feet.
            int bone = r->points[v].joints[0];
            if (bone == left || bone == right) {
                float reach = fmaxf(0,fminf(1,(y-points[v].y)/height*4-3));
                points[v].y -= SS*reach*(bone == left ? 6 : 3);
            }
        }
    }
    if (slot == CHEF_KING || slot == CHEF_SPONGE) {
        // A prop attaches at the free palm while cooking, separate
        // from the mouth socket on the resident's street drawing.
        int first = who == NEPTUNE ? KING_HAND : BOB_RIGHT;
        Vector2 hand = {0};
        for (int i = first; i < first+4; ++i) {
            hand.x += (points[i].x-x)/(4*SS);
            hand.y += (points[i].y-y)/(4*SS);
        }
        cast->anchor[slot] = hand;
    } else if (who == NEPTUNE || who == MAN_RAY) {
        // Follow the moving mouth card through each bite and sip.
        int first = who == NEPTUNE ? KING_MOUTH : RAY_MOUTH;
        Vector2 mouth = {0};
        for (int i = first; i < first+4; ++i) {
            mouth.x += (points[i].x-center)/(4*SS);
            mouth.y += (points[i].y-y)/(4*SS);
        }
        cast->anchor[slot] = mouth;
    } else if (who == SPONGEBOB || who == PATRICK) {
        // The wand occupies the right hand, so carry the leash in the left.
        int hand = who == PATRICK ? STAR_RIGHT : blowing ? BOB_LEFT : BOB_RIGHT;
        Vector3 p = points[hand];
        if (who == SPONGEBOB) {
            for (int i = 1; i < 4; ++i) {
                p.x += points[hand+i].x;
                p.y += points[hand+i].y;
            }
            p.x *= .25f;
            p.y *= .25f;
        }
        cast->anchor[slot] = (Vector2){(p.x-x)/SS,(p.y-y)/SS};
    } else cast->anchor[slot] = (Vector2){scale*joint.x,y/SS-(cell/COLS*CELL+BASE)-scale*(joint.y-floor)};
    Texture2D skin = slot == ALLOWANCE_PEARL ? cast->pearl_reverse : dress.skin;
    if (snow) {
        // Measure from the shifted sheet origin. draw_cell undoes that shift.
        cast->snow_body[who] = part_bounds(r,points,0,r->body_triangles,x,y);
        cast->snow_outfit[who] = dress.vertices ?
            part_bounds(dress.rig,points+r->vertices-dress.vertex,dress.first,dress.end,x,y) : (Rectangle){0};
    }
    triangles(r,points,0,r->body_triangles,skin,false);
    if (dress.vertices)
        triangles(dress.rig,points+r->vertices-dress.vertex,dress.first,dress.end,dress.sheet,false);
    if (grin) santa_grin(dress.grin,&pose[rig_joint(r,"BN_HEAD")],x,y+scale*SS*floor,scale*SS);
    if (snow && g->snowballs.throwers[who].frame && g->snowballs.throwers[who].frame <= snow_release(who)+1) {
        Vector3 ball[5];
        for (int j = 0; j < snow->vertices; ++j) {
            Vector3 p = vertex(&snow->points[j],pose);
            ball[j] = (Vector3){x+SS*scale*p.x,y-SS*scale*(p.y-floor),-.5f+.09f*p.z};
        }
        triangles(snow,ball,0,snow->triangles,cast->wand,false);
    }
    if (snow && g->winter.snow && g->snowballs.throwers[who].struck) {
        EndShaderMode();
        draw_struck(&g->snowballs.throwers[who],(Vector2){x,y},cast_info[who].height,SS);
        BeginShaderMode(cast->cutout);
    }
    if (who == GENE) {
        CriticPose notes = critic_pose(g,slot);
        Vector3 grip = points[GENE_FAR_FIN];
        if (slot == GENE || notes.active)
            gene_face(art,g,&pose[anchor],notes,x,y+scale*SS*floor,scale*SS);
        held_clipboard(cast,art->ui[UI_CLIPBOARD],(Vector2){grip.x,grip.y},notes,SS);
    }
    if (talk) {
        const RigMatrix *head = &pose[rig_joint(r,"BN_HEAD")];
        float origin = y+scale*SS*floor;
        if (who == PEARL) pearl_face(cast,head,&pose[rig_joint(r,"BN_EYES_OPEN")],x,origin,scale*SS,face);
        else krabs_speech(cast->money,head,x,origin,scale*SS,face);
    }
    if (slot == PEARL) {
        // Both facings use the same pose and mouth. The spare cell on the
        // last row keeps the P readable whichever way a scene draws her.
        rlPushMatrix();
        rlTranslatef((PEARL_RIGHT%COLS-PEARL%COLS)*SIDE,(PEARL_RIGHT/COLS-PEARL/COLS)*SIDE,0);
        triangles(r,points,0,r->body_triangles,cast->pearl_reverse,false);
        rlPopMatrix();
    }
    if (receiving && !cast->furry[who] && gift_frame(g,who) >= GIFT_CATCH)
        present_gift(cast->presents[g->receiving[who].food == CAPSIZE],cast->gift[who],x,y);
    if (carrying) {
        Vector3 tip = points[fin];
        Vector2 hip = {x+SS*cast->anchor[slot].x,y+SS*cast->anchor[slot].y};
        cast->anchor[slot] = (Vector2){(tip.x-x)/SS,(tip.y-y)/SS};
        held_prop(cast,who,hip,(Vector2){tip.x,tip.y},SS);
    }
    if (slot == LARRY && at_lagoon(g) && job->kind == LIFEGUARD && !job->travel && job->ticks > 0) {
        // The notch in the pincer is painted into Larry's forearm. Locate
        // it in the posed claw triangle, so the ring follows his breathing.
        const Vector3 *claw = &points[LARRY_CLAW];
        Vector3 grip = {.13f*claw[0].x+.32f*claw[3].x+.55f*claw[4].x,
                        .13f*claw[0].y+.32f*claw[3].y+.55f*claw[4].y,claw[0].z};
        EndShaderMode();
        life_ring(grip,SS,(g->clock.ticks%(600*SIM_HZ)+g->clock.remainder)/SIM_HZ);
        BeginShaderMode(cast->cutout);
    }
    if (is_officer(who))
        officer_head(cast,g,who,&pose[rig_joint(r,"BN_HEAD")],x,y,scale,width);
    if (blowing) triangles(r,points,cast->wand_first,r->triangles,dress.wand,false);
    if (props && who == SPONGEBOB) headguard(cast->headguard,points);
    if (props) {
        Texture2D sheet = who == SQUIDWARD ? cast->clarinet : who == SQUILLIAM ? cast->mirror :
                          who == KRABS ? cast->money :
                          who == PLANKTON || is_bot(who) ? cast->drum : cast->gloves;
        if (who == PLANKTON && (slot == PREVIEW_JOB || !g->walkers[who].left)) sheet = cast->drum_reverse;
        int end = who == SPONGEBOB ? cast->wand_first : r->triangles;
        triangles(r,points,r->body_triangles,end,sheet,who == SPONGEBOB);
    }
}

enum { SEAT_ZOOM = 4 };
static const Vector2 wheel_hub = {6,6.45f};

// Seat-local, Y up. Use the same two rotating spoke ends for the wheel
// and the palm targets, including during recoil.
static Vector2 spoke(float angle)
{
    return (Vector2){wheel_hub.x+4.7f*cosf(angle),wheel_hub.y+4.7f*sinf(angle)};
}

static void steer(const RigData *r, RigMatrix *pose, float angle)
{
    for (int i = 0; i < 2; ++i) {
        RigMatrix *upper = &pose[rig_joint(r,i ? "BN_SHOULDER_R" : "BN_SHOULDER_L")];
        RigMatrix *lower = &pose[rig_joint(r,i ? "BN_ELBOW_R" : "BN_ELBOW_L")];
        Vector2 root = pivot(upper), old = pivot(lower);
        int hand = i ? BOB_RIGHT : BOB_LEFT;
        Vector2 palm = {0};
        for (int j = 0; j < 4; ++j) {
            Vector3 v = vertex(&r->points[hand+j],pose);
            palm.x += .25f*v.x;
            palm.y += .25f*v.y;
        }
        Vector2 grip = spoke(angle+(i ? 0 : PI));
        Vector2 mid = i ? (Vector2){grip.x+4.6f,grip.y+.4f-2*sinf(angle)} :
                          elbow(root,grip,7.6,5.4);
        aim(upper,root,mid,old);
        // The far sleeve includes the elbow cap. Tuck the open end of
        // the forearm under it rather than exposing the atlas seam.
        if (i) mid.x -= .72f;
        aim(lower,mid,grip,palm);
        upper->m[2][3] = i ? -.35f : .45f;
        lower->m[2][3] = .6f;
    }
}

static void seated(const Art *art, const Game *g, int slot, LessonPose p, float angle)
{
    Cast *cast = art->cast;
    int who = actor(cast,slot);
    bool driver = who == SPONGEBOB;
    const RigData *r = &cast->models[who];
    RigMatrix pose[48];
    rig_sample(r,IDLE,0,pose);
    float lean = .16f*p.jolt+.025f*p.steer+.012f*sinf(4*p.time);
    float sx = driver ? 5.6f : 4.55f;
    float sy = (driver ? 5.55f : 3.8f)*(1+.012f*sinf(6*p.time)-.05f*p.jolt);
    for (int i = 0; i < r->bones; ++i) {
        RigMatrix *m = &pose[i];
        if (leg(r->names[i])) {
            *m = (RigMatrix){0};
            continue;
        }
        // Briefly squeeze both eyes shut on impact. The lids are separate
        // weighted drawings in the supplied mesh.
        if (driver && p.impact >= 0 && p.impact < .19f &&
            !strcmp(r->names[i],"BN_EYES_CLOSED")) m->m[2][3] = 1;
        m->m[0][3] += driver ? .08f : .35f;
        m->m[1][3] -= driver ? 1.68f : 1.56f;
        for (int j = 0; j < 4; ++j) {
            m->m[1][j] *= sy;
            m->m[0][j] = sx*m->m[0][j]+lean*m->m[1][j];
        }
    }
    if (driver) steer(r,pose,angle);
    float x = (slot%COLS*CELL+CELL*.5f)*SS, y = (slot/COLS*CELL+BASE)*SS;
    Dress dress = resident_dress(art,g,who);
    Vector3 points[2048];
    for (int i = 0; i < r->vertices+dress.vertices; ++i) {
        Vector3 v = vertex(i < r->vertices ? &r->points[i] : &dress.rig->points[dress.vertex+i-r->vertices],pose);
        bool hand = driver && ((i >= BOB_LEFT && i < BOB_LEFT+4) ||
                               (i >= BOB_RIGHT && i < BOB_RIGHT+4));
        points[i] = (Vector3){x+v.x*SEAT_ZOOM*SS,y-v.y*SEAT_ZOOM*SS,
                              hand ? -.15f : -.8f+.09f*v.z};
    }
    triangles(r,points,0,r->body_triangles,dress.skin,false);
    if (dress.vertices)
        triangles(dress.rig,points+r->vertices-dress.vertex,dress.first,dress.end,dress.sheet,false);
}

// Lift the wheel from the 2D batch's -1 depth to between palms and sleeves.
static void wheel(float angle)
{
    rlPushMatrix();
    rlTranslatef(0,0,.5f);
    float z = SEAT_ZOOM*SS;
    Vector2 seat = {(SCHOOL_DRIVER%COLS*CELL+CELL*.5f)*SS,(SCHOOL_DRIVER/COLS*CELL+BASE)*SS};
    Vector2 hub = {seat.x+wheel_hub.x*z,seat.y-wheel_hub.y*z};
    Color ink = {26,37,52,255};
    for (int i = 0; i < 3; ++i) {
        Vector2 v = spoke(angle+(i == 2 ? -PI/2 : i*PI));
        DrawLineEx(hub,(Vector2){seat.x+v.x*z,seat.y-v.y*z},.9f*z,ink);
    }
    DrawRing(hub,4*z,5.4f*z,0,360,48,ink);
    DrawRing(hub,4.6f*z,5*z,0,360,48,(Color){87,110,128,255});
    DrawCircleV(hub,1.55f*z,ink);
    DrawCircleV(hub,z,GOLD);
    rlPopMatrix();
}

static void pose_gary(Cast *cast, const Game *g)
{
    const RigData *r = &cast->gary;
    RigMatrix pose[48];
    float frame = g->clock.ticks%36000 + g->clock.remainder;
    rig_sample(r,g->gary.moving ? WALK : IDLE,frame,pose);
    float x = (GARY_SLOT%COLS*CELL+CELL*.5f)*SS, y = (GARY_SLOT/COLS*CELL+BASE)*SS;
    float scale = 11.5f*SS;
    // A small double nod on greeting, stretching from the grounded foot.
    float t = (float)g->gary.reaction/SIM_HZ;
    float nod = 1+.08f*sinf(PI*t)*sinf(4*PI*t);
    Vector3 points[2048];
    for (int i = 0; i < r->vertices; ++i) {
        Vector3 p = vertex(&r->points[i],pose);
        points[i] = (Vector3){x+scale*p.x,y-scale*nod*p.y,-.5f+.09f*p.z};
    }
    Vector3 shell = points[GARY_SHELL];
    cast->anchor[GARY_SLOT] = (Vector2){(shell.x-x)/SS,(shell.y-y)/SS};
    triangles(r,points,0,r->body_triangles,cast->gary_skin,false);
}

static void begin_sheet(RenderTexture2D sheet, Shader cutout)
{
    BeginTextureMode(sheet);
    ClearBackground(BLANK);
    BeginShaderMode(cutout);
    rlEnableDepthTest();
    rlDisableBackfaceCulling();
}

static void end_sheet(void)
{
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    rlDisableDepthTest();
    EndTextureMode();
}

static void render_rig(const RigData *r, const RigMatrix *pose, Texture2D skin, Vector2 origin, Vector2 scale)
{
    Vector3 points[2048];
    for (int i = 0; i < r->vertices; ++i) {
        Vector3 p = vertex(&r->points[i],pose);
        points[i] = (Vector3){origin.x+scale.x*p.x,origin.y+scale.y*p.y,-.5f+.09f*p.z};
    }
    triangles(r,points,0,r->body_triangles,skin,false);
}

void pose_sheet(const RigData *r, const RigMatrix *pose, Texture2D skin, Shader cutout, RenderTexture2D sheet,
                Vector2 origin, Vector2 scale)
{
    begin_sheet(sheet,cutout);
    render_rig(r,pose,skin,origin,scale);
    EndShaderMode();
    end_sheet();
}

void pose_rig(const RigData *r, float frame, Texture2D skin, Shader cutout, RenderTexture2D sheet,
              Vector2 origin, float scale)
{
    RigMatrix pose[48];
    rig_sample(r,0,frame,pose);
    pose_sheet(r,pose,skin,cutout,sheet,origin,(Vector2){scale,-scale});
}

void pose_actors(const Game *g, const Art *art)
{
    Cast *cast = art->cast;
    outfit_art_sync(art,&g->day);
    begin_sheet(cast->sheet,cast->cutout);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        cast->furry[i] = g->day.fur_ticks[i] > 0;
        if (day_present(&g->day,i) || (i == LARRY && at_lagoon(g) && g->day.larry_met))
            render_slot(art,g,i);
    }
    if (g->gary.visible) pose_gary(cast,g);
    cast->site_count = site_poses(g,cast->sites);
    for (int i = 0; i < cast->site_count; ++i) {
        int cell = SITE_FIRST+i;
        Vector2 foot = {(cell%COLS+.5f)*SIDE,cell/COLS*SIDE+BASE*SS};
        SitePose p = cast->sites[i];
        const RigData *rig = p.walking ? &cast->worker_walk : &cast->worker_work;
        RigMatrix pose[48];
        rig_sample(rig,0,p.frame,pose);
        render_rig(rig,pose,cast->worker_skin,foot,(Vector2){10.4f*SS,-10.4f*SS});
    }
    if (g->panel == COOKOFF_PANEL) {
        render_slot(art,g,CHEF_SPONGE);
        render_slot(art,g,CHEF_KING);
    } else if (g->panel == ALLOWANCE_PANEL) {
        render_slot(art,g,ALLOWANCE_PEARL);
        render_slot(art,g,ALLOWANCE_KRABS);
    }
    if (g->panel == WORK_PANEL && g->worker == SANDY) {
        render_slot(art,g,PREVIEW_SANDY);
        if (karate_pair(g)) render_slot(art,g,PREVIEW_SPONGE);
    }
    if (g->panel == WORK_PANEL && g->worker == SQUIDWARD) render_slot(art,g,PREVIEW_MUSIC);
    if (g->panel == WORK_PANEL && g->worker == PATRICK && resident_dress(art,g,PATRICK).outfit >= 0) {
        cast->preview_actor = PATRICK;
        render_slot(art,g,PREVIEW_JOB);
    }
    if (g->panel == JAIL_PANEL || (g->panel == WORK_PANEL && g->worker == MAN_RAY)) {
        cast->preview_actor = MAN_RAY;
        render_slot(art,g,PREVIEW_JOB);
    } else if (g->panel == CINEMA_PANEL || (g->panel == WORK_PANEL && g->worker == GENE)) {
        cast->preview_actor = GENE;
        render_slot(art,g,PREVIEW_JOB);
    } else if (g->panel == LAB_PANEL) {
        cast->preview_actor = BOT_RED;
        render_slot(art,g,PREVIEW_JOB);
    } else if (g->panel == WORK_PANEL &&
        (g->worker == JUDY || g->worker == HARRY || g->worker == DAVE ||
         g->worker == PLANKTON || g->worker == SQUILLIAM || is_bot(g->worker))) {
        cast->preview_actor = g->worker;
        render_slot(art,g,PREVIEW_JOB);
    }
    bool lesson = g->panel == SCHOOL_PANEL || (g->day.school.kind == DRIVING && g->day.school.ticks > 0);
    float angle = 0;
    if (lesson) {
        LessonPose p = lesson_pose(g);
        angle = .55f*p.steer;
        seated(art,g,SCHOOL_DRIVER,p,angle);
        seated(art,g,SCHOOL_TEACHER,p,angle);
    }
    EndShaderMode();
    if (lesson) wheel(angle);
    end_sheet();
    pose_rides(g,art);
    pose_winter(g,art);
    pose_snowballs(g,art);
}

void draw_site_worker(const Art *art, int index, Vector2 feet, float zoom, bool mask)
{
    Texture2D sheet = art->cast->sheet.texture;
    int cell = SITE_FIRST+index;
    bool left = art->cast->sites[index].left;
    Rectangle src = {cell%COLS*SIDE,sheet.height-(cell/COLS+1)*SIDE,left ? -SIDE : SIDE,-SIDE};
    Rectangle dst = {feet.x-CELL*zoom*.5f,feet.y-BASE*zoom,CELL*zoom,CELL*zoom};
    if (!mask) BeginShaderMode(art->cast->resolve);
    DrawTexturePro(sheet,src,dst,(Vector2){0},0,WHITE);
    if (!mask) EndShaderMode();
}

static void draw_cell(const Art *art, int slot, Rectangle box, bool left, Color tint, bool fur)
{
    Texture2D sheet = art->cast->sheet.texture;
    int who = slot == GARY_SLOT ? -1 : actor(art->cast,slot);
    float z = box.height/(slot == GARY_SLOT ? GARY_HEIGHT : cast_info[who].height);
    int cell = slot == PEARL && !left ? PEARL_RIGHT : sheet_cell(slot);
    Rectangle src = {cell%COLS*SIDE, sheet.height-(cell/COLS+1)*SIDE, left ? -SIDE : SIDE, -SIDE};
    Rectangle dest = {box.x+box.width*.5f-CELL*z*.5f,box.y+box.height-BASE*z,CELL*z,CELL*z};
    if (slot < RESIDENT_COUNT) {
        Vector2 shift = art->cast->snow_offset[slot];
        dest.x -= (left ? -1 : 1)*shift.x*z;
        dest.y -= shift.y*z;
    }
    if (fur) fur_sprite(art->cast,who,sheet,src,dest,(Vector2){0},0,tint,(Vector2){CELL,CELL},true);
    else DrawTexturePro(sheet,src,dest,(Vector2){0},0,tint);
}

Rectangle gary_box(const Game *g)
{
    Vector2 foot = cell_screen(g->camera,g->gary.position.x,g->gary.position.y);
    float z = zoom_scale(g->camera.zoom);
    foot.x += g->gary.shoulder*z;
    if (g->gary.transfer) {
        Vector2 from = cell_screen(g->camera,g->gary.departure.x,g->gary.departure.y);
        float u = g->gary.transfer/(float)GARY_TRANSFER;
        float t = u*u*(3-2*u);
        foot.x += (from.x-foot.x)*t;
        foot.y += (from.y-foot.y)*t-84*z*sinf(u*PI);
    }
    float h = GARY_HEIGHT*z;
    return (Rectangle){foot.x-h*.5f,foot.y-h,h,h};
}

Vector2 gary_anchor(const Art *art, Rectangle box, bool left)
{
    Vector2 offset = art->cast->anchor[GARY_SLOT];
    float z = box.height/GARY_HEIGHT;
    return (Vector2){box.x+box.width*.5f+(left ? -1 : 1)*z*offset.x,box.y+box.height+z*offset.y};
}

void draw_gary_layer(const Art *art, Rectangle box, bool left, Color tint)
{
    draw_cell(art,GARY_SLOT,box,left,tint,false);
}

void draw_gary(const Art *art, Rectangle box, bool left, Color tint)
{
    BeginShaderMode(art->cast->resolve);
    draw_gary_layer(art,box,left,tint);
    EndShaderMode();
}

void draw_actor_layer(const Art *art, int slot, Rectangle box, bool left, Color tint)
{
    draw_cell(art,slot,box,left,tint,false);
}

void draw_actor(const Art *art, int slot, Rectangle box, bool left, Color tint)
{
    const Cast *cast = art->cast;
    if (cast->masking) {
        draw_actor_layer(art,slot,box,left,tint);
        return;
    }
    int who = actor(cast,slot);
    bool independent = slot == ALLOWANCE_PEARL || slot == ALLOWANCE_KRABS ||
                       (slot == PREVIEW_JOB && who == MAN_RAY);
    if (cast->furry[who] && !independent) {
        draw_cell(art,slot,box,left,tint,true);
        return;
    }
    BeginShaderMode(art->cast->resolve);
    draw_actor_layer(art,slot,box,left,tint);
    EndShaderMode();
}

void draw_seated(const Art *art, int slot, Vector2 seat, float scale, bool left, bool mask)
{
    float h = cast_info[actor(art->cast,slot)].height*scale/SEAT_ZOOM;
    Rectangle box = {seat.x,seat.y-h,0,h};
    if (mask) draw_actor_layer(art,slot,box,left,WHITE);
    else draw_actor(art,slot,box,left,WHITE);
}

float actor_scale(int who, Rectangle box)
{
    return box.height/cast_info[who].height;
}

Vector2 actor_anchor(const Art *art, int who, Rectangle box, bool left)
{
    Vector2 offset = art->cast->anchor[who];
    float z = box.height/cast_info[actor(art->cast,who)].height;
    return (Vector2){box.x+box.width*.5f+(left ? -1 : 1)*z*offset.x,box.y+box.height+z*offset.y};
}

void draw_karate_preview(const Game *g, const Art *art, bool pair)
{
    (void)g;
    DrawEllipseV((Vector2){476,410},94,15,ColorAlpha(SKYBLUE,.33f));
    if (pair) draw_actor(art,PREVIEW_SPONGE,(Rectangle){373,309,83,103},false,WHITE);
    draw_actor(art,PREVIEW_SANDY,pair ? (Rectangle){463,294,116,119} :
                                      (Rectangle){405,259,155,158},pair,WHITE);
}
