#include "game.h"
#include "render/hunt.h"

#include <math.h>
#include <string.h>

// These are already world matrices. Apply one screen-plane transform to
// the whole branch, including the hidden drawings, about its moving pivot.
static void incline(RigMatrix *m, float x, float y, float c, float s, float stretch)
{
    for (int j = 0; j < 4; ++j) {
        float u = m->m[0][j], v = m->m[1][j];
        if (j == 3) { u -= x; v -= y; }
        m->m[0][j] = c*u-s*v*stretch;
        m->m[1][j] = s*u+c*v*stretch;
    }
    m->m[0][3] += x;
    m->m[1][3] += y;
}

static void squid_smile(const RigData *r, RigMatrix *pose, const RigMatrix *head)
{
    int happy = rig_joint(r,"BN_MOUTH_HAPPY"), frown = rig_joint(r,"BN_MOUTH_FROWN");
    if (happy < 0 || frown < 0) return;

    // The walk parks the grin behind the forehead. Seat it in head space
    // as in Squidward_S_Cheer, with a shallower opening for an ordinary smile.
    // The old mouth extends beyond the cheeks, so tuck its ends in too.
    RigMatrix *mouth = &pose[happy];
    *mouth = *head;
    for (int j = 0; j < 3; ++j) {
        mouth->m[j][3] -= .141f*head->m[j][1]+.12f*head->m[j][2];
        mouth->m[j][2] *= .68f;
        pose[frown].m[j][1] *= .05f;
        pose[frown].m[j][2] *= .05f;
    }
    pose[frown].m[2][3] -= .2f;
}

static float accent(float time, float center, float radius)
{
    float u = fmaxf(0,1-fabsf(time-center)/radius);
    return u*u*(3-2*u);
}

// The fish have a single rigid fin. Other walkers have a shoulder and
// elbow, so take both pieces through the arc around the shoulder.
static void gesture(const RigData *r, RigMatrix *pose, bool right, float angle)
{
    int shoulder = rig_joint(r,right ? "BN_SHOULDER_R" : "BN_SHOULDER_L");
    if (shoulder < 0 || !angle) return;
    int elbow = rig_joint(r,right ? "BN_ELBOW_R" : "BN_ELBOW_L");
    float x = pose[shoulder].m[0][3], y = pose[shoulder].m[1][3];
    float c = cosf(angle), s = sinf(angle);
    incline(&pose[shoulder],x,y,c,s,1);
    if (elbow >= 0) incline(&pose[elbow],x,y,c,s,1);
}

static void raise_leg(const RigData *r, RigMatrix *pose, bool right, float angle)
{
    int thigh = rig_joint(r,right ? "BN_THIGH_R" : "BN_THIGH_L");
    if (thigh < 0 || !angle) return;
    float x = pose[thigh].m[0][3], y = pose[thigh].m[1][3];
    int chain[] = {thigh,rig_joint(r,right ? "BN_KNEE_R" : "BN_KNEE_L"),
                   rig_joint(r,right ? "BN_FOOT_R" : "BN_FOOT_L"),
                   rig_joint(r,right ? "BN_TOE_R" : "BN_TOE_L")};
    for (int j = 0; j < 4; ++j)
        if (chain[j] >= 0) incline(&pose[chain[j]],x,y,cosf(angle),sinf(angle),1);
}

void rig_hunt(const RigData *r, RigMatrix *pose, int who, HuntingPose p)
{
    bool pat = who == PATRICK;
    float tilt = .10f*p.windup-.14f*p.strike-.06f*p.land;
    float stretch = 1-.08f*p.windup+.035f*p.strike-.09f*p.land;
    for (int j = 0; j < r->bones; ++j)
        incline(&pose[j],0,0,cosf(tilt),sinf(tilt),stretch);
    gesture(r,pose,true,(pat ? .18f : .43f)*p.windup-(pat ? .24f : .58f)*p.strike);
    gesture(r,pose,false,.18f*p.windup-.38f*p.strike+.24f*p.rest);
    raise_leg(r,pose,true,.4f*p.strike);
    raise_leg(r,pose,false,-.52f*p.strike);
}

static void street_pose(const Game *g, int who, const RigData *r, RigMatrix *pose)
{
    const Encounters *e = &g->encounters;
    bool lead = who == e->lead;
    float left = e->left-g->clock.remainder;
    float tilt, bounce, stretch;
    if (e->kind == STREET_STUMBLE && lead) {
        float f = STUMBLE_TICKS-left;
        float slip = accent(f,8,8), impact = accent(f,STUMBLE_IMPACT,7);
        float hop = accent(f,30,10)+accent(f,50,9)+.6f*accent(f,68,8);
        float hurt = accent(f,49,47);
        raise_leg(r,pose,true,1.05f*slip+.92f*hurt+.28f*hop);
        gesture(r,pose,false,-1.7f*slip-.7f*hop);
        gesture(r,pose,true,1.6f*slip+.52f*hurt);
        tilt = .25f*slip-.19f*impact-.17f*hurt;
        bounce = .72f*hop;
        stretch = 1-.22f*impact+.07f*hop;
    } else if (e->kind == STREET_JIG) {
        float f = JIG_TICKS-left;
        float wave = sinf(f*PI/12);
        float ease = fminf(1,fminf(f,left)/10);
        float step = wave*ease;
        raise_leg(r,pose,true,.78f*fmaxf(0,step));
        raise_leg(r,pose,false,-.7f*fmaxf(0,-step));
        gesture(r,pose,true,.75f*ease-.64f*step);
        gesture(r,pose,false,-.66f*ease-.51f*step);
        tilt = .15f*step;
        bounce = .36f*step*step;
        stretch = 1-.07f*ease+.13f*step*step;
    } else {
        // The second walker answers a beat later. At a stumble onlookers
        // startle first and lean in to see that their neighbor is all right.
        bool hello = e->kind == STREET_HELLO;
        float f = hello ? HELLO_TICKS-left-(lead ? 0 : 25) :
                          STUMBLE_TICKS-left-STUMBLE_IMPACT-who%6;
        float bow = accent(f,22,17)+.52f*accent(f,45,13);
        float spring = accent(f,10,9);
        bool wave = hello && (lead || e->variant%2) && who != LARRY && who != PUFF;
        if (wave) {
            float up = fminf(1,fmaxf(0,fminf(f,57-f)/12));
            gesture(r,pose,true,up*(1.71f+.32f*sinf(f*PI/8)));
        }
        tilt = hello ? -.12f*bow : .13f*spring-.21f*accent(f,43,33);
        bounce = (hello ? .16f : .45f)*spring;
        stretch = 1-.08f*bow+.05f*spring;
    }
    float c = cosf(tilt), s = sinf(tilt);
    for (int j = 0; j < r->bones; ++j) {
        incline(&pose[j],0,0,c,s,stretch);
        pose[j].m[1][3] += bounce;
    }
}

void rig_mood(const Game *g, int who, const RigData *r, RigMatrix *pose)
{
    Face face = encounter_annoyed(g,who) ? FACE_ANNOYED : g->moods[who].face;
    if (bubble_rider(g,who)) {
        float f = BUBBLE_TICKS-g->encounters.left+g->clock.remainder;
        float air = fmaxf(0,fminf(1,fminf((f-34)/14,(112-f)/10)));
        float wobble = air*sinf(f*.26f);
        float tilt = .10f*air*sinf(f*.16f);
        gesture(r,pose,true,air*1.14f+.38f*wobble);
        gesture(r,pose,false,-air*1.08f+.32f*wobble);
        raise_leg(r,pose,true,.39f*air+.31f*wobble);
        raise_leg(r,pose,false,-.32f*air+.28f*wobble);
        for (int j = 0; j < r->bones; ++j)
            incline(&pose[j],0,0,cosf(tilt),sinf(tilt),1-.11f*accent(f,113,6));
        face = f < 52 || f > 101 ? FACE_CURIOUS : FACE_HAPPY;
    } else if ((who == PATRICK || who == SQUIDWARD) && net_mishap(g)) {
        float f = mishap_frame(g);
        float wind = accent(f,36,16), thump = accent(f,NET_CONTACT,7);
        float tug = accent(f,70,19), snap = accent(f,NET_RELEASE,8);
        float tilt, stretch;
        if (who == PATRICK) {
            gesture(r,pose,true,.55f*wind-.38f*thump+.17f*tug+.58f*snap);
            gesture(r,pose,false,-.4f*wind-.61f*tug-.53f*snap);
            tilt = .14f*wind-.23f*thump+.10f*tug+.16f*snap;
            stretch = 1-.08f*wind-.13f*tug+.06f*snap;
            face = f < NET_CONTACT ? FACE_HAPPY : FACE_CURIOUS;
        } else {
            float yank = accent(f,NET_CONTACT+8,15)+.85f*accent(f,NET_RELEASE-9,15);
            gesture(r,pose,true,1.3f*yank+.42f*accent(f,20,20));
            gesture(r,pose,false,-1.2f*yank);
            raise_leg(r,pose,true,.51f*yank);
            raise_leg(r,pose,false,-.39f*yank);
            tilt = .12f*thump+.08f*yank*sinf(f*.48f)-.15f*snap;
            stretch = 1-.12f*thump+.04f*snap-.09f*accent(f,98,6);
        }
        for (int j = 0; j < r->bones; ++j)
            incline(&pose[j],0,0,cosf(tilt),sinf(tilt),stretch);
    } else if (street_reaction(g,who)) {
        street_pose(g,who,r,pose);
        face = g->encounters.kind != STREET_STUMBLE ? FACE_HAPPY :
               g->encounters.lead == who ? FACE_ANNOYED : FACE_CURIOUS;
    }
    bool happy = face == FACE_HAPPY, curious = face == FACE_CURIOUS;
    bool annoyed = face == FACE_ANNOYED;
    bool fish = who == DAVE || who == JUDY || who == HARRY;
    bool torso = who == SPONGEBOB || who == PLANKTON || is_bot(who);
    int root = rig_joint(r,fish ? "BN_HIP" : torso ? "BN_BODY" : "BN_HEAD");
    if (root < 0) return;
    RigMatrix head = pose[root];
    float x = head.m[0][3], y = head.m[1][3];

    // Tie the eyelid swap to active time rather than stride distance: stopping
    // partway through a step mustn't strand a walker with their eyes closed.
    int period = 109+who*7;
    float t = (float)((g->clock.ticks+31*(who+1))%period)+g->clock.remainder;
    bool blink = t < (annoyed ? 7 : happy ? 5 : 3);
    float beat = sinf(2*PI*t/period);
    float tilt = curious ? .112f+.022f*beat : annoyed ? -.085f :
                 happy ? .036f+.027f*beat : 0;
    float stretch = curious ? 1.035f : annoyed ? .944f : happy ? 1.025f+.015f*beat : 1;
    if (fish || torso) {
        // Faces painted on the torso: take the sleeves along, leave feet planted.
        tilt *= .64f;
        stretch = 1+(stretch-1)*.65f;
    }
    float c = cosf(tilt), s = sinf(tilt);
    if (who == SQUIDWARD) {
        if (happy) squid_smile(r,pose,&head);
        // The clip closes both lids as it retracts the pupils. Don't raise
        // the top lid independently during that swap or the whites show.
        int pupils = rig_joint(r,"BN_EYES_PUPILS");
        blink = pupils < 0 || pose[pupils].m[2][3] < head.m[2][3]+.04f;
    }
    for (int i = 0; i < r->bones; ++i) {
        const char *name = r->names[i];
        RigMatrix *m = &pose[i];
        if (is_bot(who)) {
            // Tip the casing, including both lights, antennae and the magnet
            // arm. The original clips drive the lights' depth switches.
            if (face != FACE_NORMAL && strcmp(name,"BN_ROOT") && !strstr(name,"THIGH") &&
                !strstr(name,"KNEE") && !strstr(name,"WHEEL"))
                incline(m,x,y,c,s,1);
            continue;
        }
        bool eye = !strncmp(name,"BN_EYE",6);
        bool mouth = !strncmp(name,"BN_MOUTH",8);
        bool arm = (fish || torso) &&
                   (strstr(name,"SHOULDER") || strstr(name,"ELBOW"));
        if (i != root && !eye && !mouth && !arm) continue;

        if (who == PLANKTON) {
            // The antennae and grin also use the EYES prefix. Only the
            // iris and yellow eye retract together for a blink.
            if (!strcmp(name,"BN_EYES_OPEN")) {
                m->m[2][3] = head.m[2][3]+(blink ? -.13f : .009f);
                if (annoyed) incline(m,m->m[0][3],m->m[1][3],1,0,.72f);
            } else if (!strcmp(name,"BN_EYES_PUPIL")) {
                m->m[2][3] = head.m[2][3]+(blink ? -.12f : .014f);
                m->m[1][3] += curious ? .19f : annoyed ? .07f : 0;
            } else if (!strcmp(name,"BN_EYES_TEETHGRIN")) {
                if (annoyed || curious) m->m[2][3] -= .15f;
                else if (!happy) incline(m,m->m[0][3],m->m[1][3],1,0,.65f);
            }
        } else if (who == SPONGEBOB) {
            if (!strcmp(name,"BN_EYES_CLOSED")) {
                m->m[2][3] = head.m[2][3]+(blink ? .45f : -.6f);
            } else if (eye) {
                m->m[0][3] += curious ? .065f : annoyed ? -.065f : 0;
                m->m[1][3] += curious ? .145f : annoyed ? .09f : happy ? .045f : 0;
            } else if (mouth) {
                // The straight, impatient mouth is painted on the body.
                if (annoyed || (happy && !strcmp(name,"BN_MOUTH_SMILE"))) m->m[2][3] -= .32f;
                else if (happy) m->m[2][3] += .16f;
            }
        } else if (who == SQUIDWARD) {
            // Preserve the clip's coordinated pupil/lid blink.
            if (!strcmp(name,"BN_EYES_PUPILS")) {
                m->m[0][3] += curious ? -.035f : annoyed ? -.08f : 0;
                m->m[1][3] += curious ? .07f : 0;
            } else if (!blink && !strcmp(name,"BN_EYES_UPLIDS")) {
                m->m[1][3] += curious ? .16f : annoyed ? -.085f : happy ? .07f : 0;
            }
        } else if (eye) {
            // Krabs, Larry and Sandy have closed lids painted underneath the open
            // eyes. Patrick and the three fish have the opposite arrangement.
            bool open = !strcmp(name,"BN_EYEOPEN");
            if (open) {
                if (blink) m->m[2][3] -= .65f;
                else {
                    m->m[2][3] = head.m[2][3]+(who == KRABS ? .088f : who == LARRY ? .135f : .032f);
                    if (annoyed) {
                        float center = who == KRABS ? y+2.85f : m->m[1][3];
                        incline(m,x,center,1,0,.73f);
                    }
                }
            } else {
                m->m[2][3] = head.m[2][3]+(blink ? .15f : -.2f);
            }
        }
        if (face != FACE_NORMAL) incline(m,x,y,c,s,stretch);
    }
}
