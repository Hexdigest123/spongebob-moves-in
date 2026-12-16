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

static void check_asset(const char *name)
{
    char path[128];
    snprintf(path, sizeof path, "assets/desktop/rigs/%s.rig", name);
    RigData rig;
    if (!rig_load(&rig, path)) {
        fprintf(stderr, "Cannot load %s\n", path);
        exit(EXIT_FAILURE);
    }
    CHECK(rig.points && rig.indices && rig.clips[0].count && rig.clips[1].count);
    if (!strcmp(name, "krabs")) check_wish_props(&rig,false);
    if (!strcmp(name, "spongebob")) check_wish_props(&rig,true);
    if (!strcmp(name, "plankton")) check_drum(&rig);
    if (!strcmp(name, "larry")) check_larry(&rig);
    if (!strcmp(name, "puff")) check_puff(&rig);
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
                           "toasterbot", "officer"};
    check_sampling();
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i) check_asset(names[i]);
    return 0;
}
