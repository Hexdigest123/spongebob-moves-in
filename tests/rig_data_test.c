#include "render/rig_data.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static void check_sampling(void)
{
    RigMatrix frames[4] = {0}, out[2];
    frames[0].m[0][3] = 2;
    frames[1].m[2][1] = -4;
    frames[2].m[0][3] = 10;
    frames[3].m[2][1] = 4;
    RigData rig = {.bones = 2, .clips = {{2, frames}}};
    rig_sample(&rig, 7, 2.25f, out);
    CHECK(out[0].m[0][3] == 4 && out[1].m[2][1] == -2);
    rig_sample(&rig, 0, -0.75f, out);
    CHECK(out[0].m[0][3] == 8 && out[1].m[2][1] == 2);
    rig_sample(&rig, -1, NAN, out);
    CHECK(out[0].m[0][3] == 2 && out[1].m[2][1] == -4);
}

static void check_drum(const RigData *rig)
{
    RigClip march = rig->clips[2];
    CHECK(march.count == 56);
    // Both sticks and the drum must drive geometry in the prop pass.
    const char *parts[] = {"BN_DRUM", "BN_STICK_L", "BN_STICK_R"};
    for (int i = 0; i < 3; ++i) {
        int joint = rig_joint(rig, parts[i]);
        CHECK(joint >= 0);
        int bound = 0;
        for (int j = 3*rig->body_triangles; j < 3*rig->triangles; ++j) {
            const RigVertex *v = &rig->points[rig->indices[j]];
            if (v->joints[0] == joint) ++bound;
        }
        CHECK(bound >= 3);
        if (i == 0) continue;
        float low = INFINITY, high = -INFINITY;
        for (int f = 0; f < march.count; ++f) {
            float y = march.frames[f*rig->bones + joint].m[1][3];
            low = fminf(low, y);
            high = fmaxf(high, y);
        }
        CHECK(high - low > .1f);
    }
}

static void check_larry(const RigData *rig)
{
    // Both arms reach above the head in the second flex. At full extension
    // en route they must stay inside the 144-wide cell shared with neighbors.
    int head = rig_joint(rig,"BN_HEAD");
    int left = rig_joint(rig,"BN_ELBOW_L"), right = rig_joint(rig,"BN_ELBOW_R");
    CHECK(head >= 0 && left >= 0 && right >= 0);
    CHECK(rig->clips[2].count == 100 && rig->clips[3].count == 70);
    const RigMatrix *flex = &rig->clips[2].frames[69*rig->bones];
    CHECK(flex[left].m[1][3] > 6 && flex[right].m[1][3] > flex[head].m[1][3]);
    for (int id = 0; id < 4; ++id) {
        RigClip clip = rig->clips[id];
        for (int f = 0; f < clip.count; ++f) {
            const RigMatrix *pose = &clip.frames[f*rig->bones];
            for (int i = 0; i < rig->vertices; ++i) {
                const RigVertex *v = &rig->points[i];
                float x = 0;
                for (int j = 0; j < 4; ++j)
                    for (int k = 0; k < 4; ++k)
                        x += pose[v->joints[j]].m[0][k]*v->local[j][k];
                CHECK(fabsf(x)*9.4f < 72);
            }
        }
    }
}

static void check_puff(const RigData *rig)
{
    int mouth = rig_joint(rig,"BN_MOUTH_EAT"), head = rig_joint(rig,"BN_HEAD");
    CHECK(mouth >= 0 && head >= 0);
    CHECK(rig->clips[2].count == 100 && rig->clips[3].count == 60);
    // The eating mouth must clear the face for a bite, then tuck behind
    // the painted lips. Bare clips have no mouth track of their own.
    for (int id = 0; id < 4; ++id) {
        RigClip clip = rig->clips[id];
        int open = 0;
        for (int f = 0; f < clip.count; ++f) {
            const RigMatrix *pose = &clip.frames[f*rig->bones];
            open += pose[mouth].m[2][3] > pose[head].m[2][3];
        }
        if (id < 2) CHECK(!open);
        else CHECK(open > 0);
        if (id == 3) CHECK(open < clip.count);
    }
}

static void check_pearl(const RigData *rig)
{
    const int counts[] = {120,60,75,50};
    int head = rig_joint(rig,"BN_HEAD"), eye = rig_joint(rig,"BN_EYES_OPEN");
    int left = rig_joint(rig,"BN_ELBOW_L"), right = rig_joint(rig,"BN_ELBOW_R");
    CHECK(head >= 0 && eye >= 0 && left >= 0 && right >= 0);
    CHECK(rig->vertices >= 43);
    for (int id = 0; id < 4; ++id) {
        RigClip clip = rig->clips[id];
        CHECK(clip.count == counts[id]);
        for (int f = 0; f < clip.count; ++f) {
            const RigMatrix *pose = clip.frames+f*rig->bones;
            float floor = INFINITY, hands[2][2] = {0};
            for (int i = 0; i < rig->vertices; ++i) {
                const RigVertex *v = rig->points+i;
                float x = 0, y = 0;
                for (int j = 0; j < 4; ++j) {
                    const RigMatrix *m = &pose[v->joints[j]];
                    for (int k = 0; k < 4; ++k) {
                        x += m->m[0][k]*v->local[j][k];
                        y += m->m[1][k]*v->local[j][k];
                    }
                }
                CHECK(fabsf(x)*10.4f < 72 && (y+.04f)*10.4f < 120);
                floor = fminf(floor,y);
                // The curved tips share their elbows' joints.
                if (i < 4 || (i >= 39 && i < 43)) {
                    int side = i >= 39;
                    CHECK(v->joints[0] == (side ? left : right));
                    hands[side][0] += .25f*x;
                    hands[side][1] += .25f*y;
                }
            }
            CHECK(floor >= -.181f);
            if (id != 2 || f < 8 || f >= 32) CHECK(floor < -.08f);
            if (id == 2 && (f == 11 || f == 27)) CHECK(floor > 1.5f);
            if (id == 0) {
                CHECK(pose[left].m[0][3] < hands[1][0] && pose[right].m[0][3] > hands[0][0]);
                CHECK(hands[1][1] > 3 && hands[0][1] > 3);
            }
            if (id == 3 && (f == 5 || f == 17)) {
                CHECK(pose[eye].m[2][3] < pose[head].m[2][3]);
                for (int axis = 0; axis < 2; ++axis) {
                    const float *row = pose[head].m[axis];
                    float lip = row[3]+.4f*row[2]-1.1f*row[1];
                    for (int side = 0; side < 2; ++side)
                        CHECK(fabsf(lip-hands[side][axis]) < .3f);
                }
            }
        }
    }
}

static void check_gene(const RigData *rig)
{
    const int counts[] = {60,60,69,50};
    int head = rig_joint(rig,"BN_HEAD");
    int elbows[] = {rig_joint(rig,"BN_ELBOW_L"),rig_joint(rig,"BN_ELBOW_R")};
    CHECK(head >= 0 && elbows[0] >= 0 && elbows[1] >= 0);
    CHECK(rig->vertices == 61 && rig->triangles == 31 && rig->body_triangles == rig->triangles);
    for (int id = 0; id < 4; ++id) {
        RigClip clip = rig->clips[id];
        CHECK(clip.count == counts[id]);
        for (int f = 0; f < clip.count; ++f) {
            const RigMatrix *pose = clip.frames+f*rig->bones;
            float bottom = INFINITY, top = -INFINITY, fins[2][2] = {0};
            for (int i = 0; i < rig->vertices; ++i) {
                const RigVertex *v = rig->points+i;
                float p[2] = {0};
                for (int j = 0; j < 4; ++j)
                    for (int axis = 0; axis < 2; ++axis)
                        for (int k = 0; k < 4; ++k)
                            p[axis] += pose[v->joints[j]].m[axis][k]*v->local[j][k];
                CHECK(fabsf(p[0])*11.5f < 72);
                bottom = fminf(bottom,p[1]);
                top = fmaxf(top,p[1]);
                if ((i >= 21 && i < 25) || (i >= 41 && i < 45)) {
                    int side = i >= 41;
                    CHECK(v->joints[0] == elbows[side]);
                    for (int axis = 0; axis < 2; ++axis) fins[side][axis] += .25f*p[axis];
                }
            }
            // Same mark on every take, including both landings after the flip.
            CHECK(bottom >= -.101f && (top+.05f)*11.5f < 120);
            if (id != 2 || f < 12 || (f >= 28 && f < 33) || f >= 39) CHECK(bottom < -.099f);
            if (id == 0) CHECK((top-bottom)*11.5f > 79 && (top-bottom)*11.5f < 81);
            if (id == 2 && f == 22) CHECK(bottom > 1 && pose[head].m[1][2] < -.9f);
            if (id == 2 && f == 36) CHECK(bottom > .4f);
            if (id == 3 && (f == 5 || f == 17)) {
                // The near fin touches his lip; the far fin supports the food below.
                for (int axis = 0; axis < 2; ++axis) {
                    const float *row = pose[head].m[axis];
                    float lip = row[3]+.60f*row[2]-.05f*row[1];
                    CHECK(fabsf(lip-fins[0][axis]) < .2f);
                    CHECK(fabsf(lip-fins[1][axis]) < .6f);
                }
                CHECK(fins[0][1] > fins[1][1]);
            }
        }
    }
}

static void check_man_ray(const RigData *rig)
{
    const int counts[] = {130,40,70,50};
    int head = rig_joint(rig,"BN_HEAD_HEAD"), eyes = rig_joint(rig,"BN_HEAD_EYES");
    int mouth = rig_joint(rig,"BN_HEAD_MOUTH"), hip = rig_joint(rig,"BN_HIP");
    int glove = rig_joint(rig,"BN_ELBOW_L");
    CHECK(head >= 0 && eyes >= 0 && mouth >= 0 && hip >= 0 && glove >= 0);
    CHECK(rig->vertices == 99 && rig->body_triangles == 57 && rig->triangles == rig->body_triangles);
    for (int j = 0; j < 4; ++j) {
        CHECK(rig->points[15+j].joints[0] == glove && rig->points[48+j].joints[0] == mouth);
        CHECK(rig->points[52+j].joints[0] == eyes && rig->points[56+j].joints[0] == hip);
    }
    for (int id = 0; id < 4; ++id) {
        RigClip clip = rig->clips[id];
        CHECK(clip.count == counts[id]);
        for (int f = 0; f < clip.count; ++f) {
            const RigMatrix *pose = clip.frames+f*rig->bones;
            float bottom = INFINITY, top = -INFINITY, hand[2] = {0}, lip[2] = {0};
            for (int i = 0; i < rig->vertices; ++i) {
                const RigVertex *v = rig->points+i;
                float p[2] = {0};
                for (int j = 0; j < 4; ++j)
                    for (int axis = 0; axis < 2; ++axis)
                        for (int k = 0; k < 4; ++k)
                            p[axis] += pose[v->joints[j]].m[axis][k]*v->local[j][k];
                CHECK(fabsf(p[0])*10.4f < 72);
                bottom = fminf(bottom,p[1]);
                top = fmaxf(top,p[1]);
                for (int axis = 0; axis < 2; ++axis) {
                    if (i >= 15 && i < 19) hand[axis] += .25f*p[axis];
                    if (i >= 48 && i < 52) lip[axis] += .25f*p[axis];
                }
            }
            CHECK(bottom >= -.131f && top*10.4f < 120);
            if (id < 2) CHECK(top*10.4f > 90 && top*10.4f < 99);
            // Only the helmet flies off. Keep the grille and eyes with it,
            // then check the jump on the catch and the landing.
            CHECK(lip[1] > pose[head].m[1][3] && lip[1] < pose[eyes].m[1][3]);
            CHECK(pose[mouth].m[2][3] > pose[head].m[2][3]);
            if (id != 2 || f < 53 || f > 59) CHECK(bottom < 0);
            if (id == 2 && f == 28) CHECK(pose[head].m[1][3] > pose[hip].m[1][3]+5);
            if (id == 2 && f == 56) CHECK(bottom > .8f);
            if (id != 3) continue;
            // Support the food below the mouth from first contact through
            // the last sip. The grille opens on both bites and closes to chew.
            if (f >= 5 && f <= 28) {
                CHECK(fabsf(hand[0]-lip[0]) < .1f);
                CHECK(lip[1]-hand[1] > .3f && lip[1]-hand[1] < .5f);
            }
            if (f == 5 || f == 17) CHECK(pose[mouth].m[1][2] > 1.4f);
            if (f == 10 || f == 22) CHECK(pose[mouth].m[1][2] < .8f);
        }
    }
}

static void check_toasterbot(const RigData *rig)
{
    const int counts[] = {30,30,60,30,90,30,60};
    CHECK(rig_joint(rig,"BN_BODY") >= 0 && rig->body_triangles < rig->triangles);
    for (int id = 0; id < 7; ++id) {
        RigClip clip = rig->clips[id];
        CHECK(clip.count == counts[id]);
        // All three effects share a draw pass. Only the matching one may
        // extend away from the origin, and even the smoke must fit the cell.
        bool active = false;
        for (int f = 0; f < clip.count; ++f) {
            const RigMatrix *pose = &clip.frames[f*rig->bones];
            for (int i = 3*rig->body_triangles; i < 3*rig->triangles; ++i) {
                const RigVertex *v = &rig->points[rig->indices[i]];
                float x = 0, y = 0;
                for (int j = 0; j < 4; ++j)
                    for (int k = 0; k < 4; ++k) {
                        x += pose[v->joints[j]].m[0][k]*v->local[j][k];
                        y += pose[v->joints[j]].m[1][k]*v->local[j][k];
                    }
                if (!x && !y) continue;
                const char *name = rig->names[v->joints[0]];
                CHECK((id == 2 && !strncmp(name,"Dance_",6)) ||
                      (id == 3 && !strncmp(name,"Short_",6)) ||
                      (id == 4 && !strncmp(name,"Fall_",5)));
                CHECK(fabsf(x)*6.15f < 72 && (y+.55f)*6.15f > -24 && (y+.55f)*6.15f < 120);
                active = true;
            }
        }
        CHECK(active == (id >= 2 && id <= 4));
    }
}

static void check_wish_props(const RigData *rig, bool bubbles)
{
    int action = bubbles ? 3 : 2;
    CHECK(rig->clips[action].count == (bubbles ? 60 : 50));
    int hand = rig_joint(rig,bubbles ? "Wand_BN_WRIST_R" : "Cash_BN_HANDL_MONEY");
    int detail = rig_joint(rig,bubbles ? "Wand_BN_BUBBLE3" : "Cash_BN_EYEMONEY");
    CHECK(hand >= 0 && detail >= 0);
    bool grip = false, effect = false;
    for (int i = 3*rig->body_triangles; i < 3*rig->triangles; ++i) {
        int joint = rig->points[rig->indices[i]].joints[0];
        grip |= joint == hand;
        effect |= joint == detail;
    }
    CHECK(grip && effect);
    // At full scale no drifting bubble or airborne bill can draw in
    // another resident's atlas cell. Check the meshes, not just pivots.
    for (int f = 0; f < rig->clips[action].count; ++f) {
        const RigMatrix *pose = rig->clips[action].frames+f*rig->bones;
        for (int i = 0; i < rig->vertices; ++i) {
            const RigVertex *v = rig->points+i;
            if (bubbles && i >= rig->indices[3*rig->body_triangles] &&
                strncmp(rig->names[v->joints[0]],"Wand_",5)) continue; // inactive mitts
            float x = 0, y = 0;
            for (int j = 0; j < 4; ++j)
                for (int k = 0; k < 4; ++k) {
                    x += pose[v->joints[j]].m[0][k]*v->local[j][k];
                    y += pose[v->joints[j]].m[1][k]*v->local[j][k];
                }
            float scale = bubbles ? 10.8f : 8.2f;
            float height = (y-(bubbles ? -.18f : .02f))*scale;
            CHECK(fabsf(x)*scale < 72 && height > -24 && height < 120);
        }
    }
}

static void check_sponge_meal(const RigData *rig)
{
    RigClip clip = rig->clips[4];
    int open = rig_joint(rig,"BN_MOUTH_OPEN"), smile = rig_joint(rig,"BN_MOUTH_SMILE");
    CHECK(clip.count == 50 && open >= 0 && smile >= 0);
    // The animation uses different card names to the town model. Both bite
    // contacts must show the open mouth; restore the smile before walking.
    for (int f = 0; f < clip.count; ++f) {
        const RigMatrix *pose = clip.frames+f*rig->bones;
        bool biting = pose[open].m[2][3] > pose[smile].m[2][3];
        if (f == 5 || f == 17) CHECK(biting);
        if (f == 0 || f == 49) CHECK(!biting);
        for (int j = 0; j < rig->bones; ++j)
            if (!strncmp(rig->names[j],"Wand_",5))
                CHECK(!pose[j].m[0][3] && !pose[j].m[1][3]);
    }
}

static void place(const RigVertex *v, const RigMatrix *pose, float p[3])
{
    for (int axis = 0; axis < 3; ++axis) {
        p[axis] = 0;
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k) p[axis] += pose[v->joints[j]].m[axis][k]*v->local[j][k];
    }
}

static void check_halloween(const RigData *rig, bool angler)
{
    const int fish[8] = {40,40,40,50,50,40}, rider[8] = {30,28,0,0,0,28};
    const float floor = angler ? -.12f : -.15f;
    const int mouth = rig_joint(rig,angler ? "BN_MOUTH_OPEN" : "BN_MOUTH_FROWN");
    const int straw = rig_joint(rig,"BN_MOUTH_SLURP");
    const int mask = rig_joint(rig,"BN_EYE_MASK_UP");
    CHECK(mouth >= 0 && straw >= 0 && rig->triangles == rig->body_triangles);
    CHECK(rig->vertices == (angler ? 1444 : 1977));
    if (angler) {
        CHECK(rig->points[620].joints[0] == rig_joint(rig,"BN_ANTENNA"));
        CHECK(rig->points[798].joints[0] == rig_joint(rig,"BN_HANDL_HOLD"));
        CHECK(rig->points[939].joints[0] == rig_joint(rig,"BN_HANDR_HOLD"));
    } else {
        CHECK(rig->points[250].joints[0] == rig_joint(rig,"BN_HANDL_HOLD"));
        CHECK(rig->points[785].joints[0] == rig_joint(rig,"BN_HANDR_NORMAL"));
        CHECK(rig_joint(rig,"BN_SHOULDER_R") >= 0 && rig_joint(rig,"BN_ELBOW_R") >= 0);
        CHECK(rig_joint(rig,"BN_MOUTH_SMILE") >= 0);
        CHECK(rig->points[1716].joints[0] == rig_joint(rig,"BN_BIKE_FRONTWHEEL"));
        CHECK(mask >= 0 && rig_joint(rig,"BN_MOUTH_CHEW") >= 0 && rig_joint(rig,"BN_MOUTH_YELL") >= 0);
    }
    for (int id = 0; id < 8; ++id) {
        RigClip clip = rig->clips[id];
        CHECK(clip.count == (angler ? fish[id] : rider[id]));
        for (int f = 0; f < clip.count; ++f) {
            const RigMatrix *pose = clip.frames+f*rig->bones;
            for (int i = 0; i < rig->vertices; ++i) {
                float p[3];
                place(&rig->points[i],pose,p);
                float height = (p[1]-floor)*10.4f;
                CHECK(fabsf(p[0])*10.4f < 72 && height > -24 && height < 120);
            }
            // Inactive mouth drawings shrink to 5% of their usual size.
            if (angler) {
                if (id == 3 && (f == 5 || f == 17)) CHECK(pose[mouth].m[1][2] > 1.2f);
                if (id == 3 && f >= 24) CHECK(pose[mouth].m[1][2] < .1f);
                CHECK((pose[straw].m[1][2] > .5f) == (id == 4 && f >= 5 && f <= 28));
            } else {
                // Idle has his mask up, leaving the mouth free for a meal.
                CHECK((pose[mask].m[1][2] > .5f) == (id == 0));
                CHECK((pose[mouth].m[1][2] > .5f) == (id == 0 || (id == 5 && f >= 8 && f < 15)));
            }
        }
    }
}

// How far one joint, or any, takes a corner from a frame to the next. The last
// frame leads to the first.
static float stride(const RigData *rig, const char *joint, int f)
{
    const RigClip clip = rig->clips[0];
    const RigMatrix *pose = clip.frames+f*rig->bones, *next = clip.frames+(f+1)%clip.count*rig->bones;
    float most = 0, a[3], b[3];
    for (int i = 0; i < 3*rig->triangles; ++i) {
        const RigVertex *v = &rig->points[rig->indices[i]];
        if (joint && strcmp(rig->names[v->joints[0]],joint)) continue;
        place(v,pose,a);
        place(v,next,b);
        most = fmaxf(most,hypotf(hypotf(a[0]-b[0],a[1]-b[1]),a[2]-b[2]));
    }
    return most;
}

static void check_wheel(const RigData *rig)
{
    for (int f = 0; f < 120; ++f) {
        float step = stride(rig,NULL,f), a[3], b[3];
        CHECK(step > .038f && step < .046f); // It turns evenly.
        // Each glove has a joint of its own and stays upright within 7 degrees.
        for (int i = 0; i < 6; ++i) {
            const RigVertex *v = &rig->points[218+4*i];
            CHECK(!strncmp(rig->names[v->joints[0]],"BN_HAND",7));
            CHECK(!i || v->joints[0] != v[-4].joints[0]);
            place(v,rig->clips[0].frames+f*rig->bones,a);
            place(v+3,rig->clips[0].frames+f*rig->bones,b);
            CHECK(fabsf(atan2f(b[0]-a[0],b[1]-a[1])) < .122f);
        }
    }
}

static void check_coaster(const RigData *rig)
{
    static const struct { const char *joint; float step; } parts[] = {
        {"BN_ROOT",0}, {"BN_FIST",.022f}, {"BN_ROPE",.004f}, {"BN_SAW",.154f}
    };
    for (int f = 0; f < 600; ++f) {
        for (int i = 0; i < 4; ++i) CHECK(stride(rig,parts[i].joint,f) <= parts[i].step);
        // The car runs its lap. It leaps back to the start while it waits, not
        // on the last frame, which has to lead to the first.
        float car = stride(rig,"BN_CAR",f);
        CHECK(f < 540 ? car < .31f : f < 599 || car < .0001f);
    }
}

// Rusty Rickets and his ghosts: idle, walk, angry, eat, drink and the angry walk.
static void check_ghost(const RigData *rig)
{
    for (int id = 0; id < 8; ++id) CHECK((id < 6) == (rig->clips[id].count > 0));
    CHECK(rig->body_triangles == rig->triangles && rig_joint(rig,"BN_HEAD") >= 0);
}

static void check_asset(const char *name)
{
    char path[128];
    snprintf(path, sizeof path, "assets/desktop/rigs/%s.rig", name);
    RigData rig;
    if (!rig_load(&rig, path)) {
        fprintf(stderr, "Cannot load %s\n", path);
        exit(EXIT_FAILURE);
    }
    const int lap = !strcmp(name,"ferris-wheel") ? 120 : !strcmp(name,"rollercoaster") ? 600 : 0;
    CHECK(rig.points && rig.indices && rig.clips[0].count);
    if (lap) CHECK(rig.clips[0].count == lap && !rig.clips[1].count && rig.body_triangles == rig.triangles);
    else CHECK(rig.clips[1].count);
    if (lap == 120) check_wheel(&rig);
    if (lap == 600) check_coaster(&rig);
    static const char *const ghosts[] = {"rusty","casper","cyclops","gargoyle","godzilla","goober"};
    for (int i = 0; i < 6; ++i) if (!strcmp(name,ghosts[i])) check_ghost(&rig);
    if (!strcmp(name, "krabs")) check_wish_props(&rig,false);
    if (!strcmp(name, "spongebob")) {
        check_wish_props(&rig,true);
        check_sponge_meal(&rig);
    }
    if (!strcmp(name, "plankton")) check_drum(&rig);
    if (!strcmp(name, "larry")) check_larry(&rig);
    if (!strcmp(name, "puff")) check_puff(&rig);
    if (!strcmp(name, "pearl")) check_pearl(&rig);
    if (!strcmp(name, "gene")) check_gene(&rig);
    if (!strcmp(name, "manray")) check_man_ray(&rig);
    if (!strcmp(name, "angler")) check_halloween(&rig,true);
    if (!strcmp(name, "slasher")) check_halloween(&rig,false);
    if (!strcmp(name, "jenkins")) {
        static const int frames[8] = {150,40,66,63,45,40};
        CHECK(rig.bones == 37 && rig.vertices == 1227 && rig.triangles == 1147);
        for (int i = 0; i < 8; ++i) CHECK(rig.clips[i].count == frames[i]);
        CHECK(rig.points[455].joints[0] == rig_joint(&rig,"BN_HANDR_NORMAL"));
    }
    if (!strcmp(name, "gary")) {
        CHECK(rig.clips[0].count == 60 && rig.clips[1].count == 60);
        // The leash attaches to the shell at vertex 108 in actors.c.
        CHECK(rig.vertices > 108 && rig.points[108].joints[0] == rig_joint(&rig,"BN_BODY"));
    }
    if (!strcmp(name,"neptune")) {
        CHECK(rig.clips[0].count == 120 && rig.clips[1].count == 80);
        CHECK(rig.clips[2].count == 55 && rig.clips[3].count == 58);
        for (int i = 0; i < 4; ++i) {
            CHECK(rig.points[78+i].joints[0] == rig_joint(&rig,"BN_MOUTH_AYEAH"));
            CHECK(rig.points[64+i].joints[0] == rig_joint(&rig,"BN_ELBOW_L"));
        }
        for (int id = 0; id < 4; ++id) {
            RigClip clip = rig.clips[id];
            for (int f = 0; f < clip.count; ++f)
                for (int i = 0; i < rig.vertices; ++i) {
                    const RigVertex *v = rig.points+i;
                    float x = 0, y = 0;
                    for (int j = 0; j < 4; ++j) {
                        const RigMatrix *bone = &clip.frames[f*rig.bones+v->joints[j]];
                        for (int k = 0; k < 4; ++k) {
                            x += bone->m[0][k]*v->local[j][k];
                            y += bone->m[1][k]*v->local[j][k];
                        }
                    }
                    CHECK(fabsf(x)*8.25f < 72 && (y+.25f)*8.25f < 120 && (y+.25f)*8.25f > -24);
                }
        }
    }
    if (!strcmp(name, "toasterbot")) check_toasterbot(&rig);
    if (!strcmp(name, "officer")) {
        int head = rig_joint(&rig,"BN_HEAD"), eyes = rig_joint(&rig,"BN_EYEOPEN");
        CHECK(head >= 0 && eyes >= 0 && rig.clips[3].count == 50);
        for (int i = 0; i < 3*rig.triangles; ++i) {
            int bone = rig.points[rig.indices[i]].joints[0];
            CHECK(bone != head && bone != eyes);
        }
    }
    CHECK(rig_joint(&rig, "") == -1);
    for (int i = 0; i < rig.bones; ++i) CHECK(rig_joint(&rig, rig.names[i]) == i);
    for (int id = 0; id < 8; ++id) {
        RigClip clip = rig.clips[id].count ? rig.clips[id] : rig.clips[0];
        // A prop-only motion can use centimeters instead of world units;
        // loading it onto the body would project arms across adjacent cells.
        for (int i = 0; i < clip.count*rig.bones; ++i)
            for (int k = 0; k < 3; ++k)
                for (int j = 0; j < 4; ++j)
                    CHECK(fabsf(clip.frames[i].m[k][j]) < 32);
        RigMatrix out[48];
        rig_sample(&rig, id, -0.5f, out);
        for (int i = 0; i < rig.bones; ++i) {
            RigMatrix last = clip.frames[(clip.count - 1)*rig.bones + i];
            for (int r = 0; r < 3; ++r)
                for (int j = 0; j < 4; ++j)
                    CHECK(out[i].m[r][j] == (float)((last.m[r][j] + (double)clip.frames[i].m[r][j])/2));
        }
    }
    rig_free(&rig);
    CHECK(!rig.bones && !rig.points && !rig.indices && !rig.clips[0].frames);
    rig_free(&rig);
}

int main(void)
{
    const char *names[] = {"krabs", "spongebob", "dave", "patrick",
                           "squidward", "sandy", "judy", "harry", "plankton", "larry", "puff",
                           "toasterbot", "officer", "neptune", "pearl", "gene", "manray", "gary",
                           "ferris-wheel", "rollercoaster",
                           "rusty", "casper", "cyclops", "gargoyle", "godzilla", "goober", "angler", "slasher", "jenkins"};
    check_sampling();
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i) check_asset(names[i]);
    return 0;
}
