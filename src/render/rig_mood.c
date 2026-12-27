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

static void bend_arm(RigMatrix *pose, const int chain[4], const float turns[3])
{
    for (int k = 0; k < 3 && chain[k] >= 0; ++k) {
        RigMatrix *m = &pose[chain[k]];
        float x = m->m[0][3], y = m->m[1][3], c = cosf(turns[k]), s = sinf(turns[k]);
        for (int j = k; j < 4 && chain[j] >= 0; ++j)
            incline(&pose[chain[j]],x,y,c,s,1);
    }
}

// Shoulder, elbow and (for Krabs) claw turns in degrees from the supplied
// hands-on-hips stance. Each line picks up the other actor's last reaction.
typedef struct {
    float tick, lean, chin, look_down;
    float arm[2][3]; // Near arm, then the one reaching across the counter.
} TalkPose;

static const TalkPose pearl_lines[ALLOWANCE_LINES][5] = {
    { // Catch his eye, touch her chest, hold out a fin on "double".
        { 8, -4, -4, 0, {{ 18, 31}, { -4,  8}}},
        {16, -1,  3, 0, {{ 30, 47}, {  1, 24}}},
        {26, -6, -6, 1, {{ 16, 29}, {  4, 87}}},
        {44, -3,  3, 0, {{  0,  0}, { 20,107}}},
        {64, -2,  5, 0, {{  0,  0}, {  9, 97}}}
    }, { // Hopeful at "twice", then watch the coin go and fold her arm back.
        {10, -5, -2, 0, {{  0,  0}, {  4, 91}}},
        {23, -2,  6, 0, {{ 15, 20}, { 18,109}}},
        {38, -1,  5, 0, {{ 17, 26}, { 16,107}}},
        {54, -5,-11, 1, {{  0,  0}, {  3, 68}}},
        {72,  5, -5, 0, {{  0,  0}, {  0,  0}}}
    }, { // Chin up for "Hey!". Offer to work the counter.
        { 7,  6,  4, 0, {{  0,  0}, {  0,  0}}},
        {15,  4, -6, 0, {{  0,  0}, {  0,  0}}},
        {29, -3,  1, 0, {{  1,  7}, { 12, 97}}},
        {47, -6, -8, 1, {{ 39, 39}, {  7, 90}}},
        {68, -2,  1, 0, {{ 27, 38}, {  1, 18}}}
    }, { // Follow the claw, lean in to accept, then nod.
        {16, -5, -5, 1, {{ 22, 36}, {  1, 24}}},
        {32, -6, -9, 1, {{ 11, 15}, { -2, 86}}},
        {48, -1,  5, 0, {{ 34, 41}, { 14,103}}},
        {57, -5, -8, 0, {{ 39, 51}, {  0, 85}}},
        {74,  0,  4, 0, {{ 31, 40}, {  6, 98}}}
    }
};

static const TalkPose krabs_lines[ALLOWANCE_LINES][5] = {
    { // Listen, recoil at the price, then guard his wallet.
        {10, -3, -5, 0, {{ 0, 0, 0}, { 0,  0,   0}}},
        {20, -4, -6, 0, {{ 0, 0, 0}, { 1, 10,  -5}}},
        {29,  7, 11, 1, {{34,18,98}, {12, 70, -32}}},
        {44,  4, -6, 1, {{45, 7,96}, { 4, 37, -40}}},
        {63,  3,  5, 0, {{41, 5,90}, { 0,  0,   0}}}
    }, { // Count off "twice", pause, then take one back.
        { 7, -4, -5, 0, {{30,10,75}, {11, 83, -51}}},
        {20,  4,  6, 0, {{ 0, 0, 0}, {26,126, -86}}},
        {36,  2,  2, 0, {{ 0, 0, 0}, {20,118, -84}}},
        {48, -7,-10, 1, {{ 0, 0, 0}, {10,120,-141}}},
        {68,  2,  4, 0, {{35, 7,94}, { 6, 45, -35}}}
    }, { // Let her finish. Glance down at the till and back at her.
        {12,  2,  4, 0, {{35, 7,94}, { 6, 45, -35}}},
        {24,  5,  9, 0, {{26,13,72}, { 2,  2,   0}}},
        {39, -3, -5, 0, {{ 0, 0, 0}, { 0,  0,   0}}},
        {52, -6,-10, 1, {{ 0, 0, 0}, { 3, 63, -61}}},
        {68, -2, -2, 0, {{ 0, 0, 0}, { 7, 79, -65}}}
    }, { // Indicate the register, press the key, extend a claw on "deal".
        {10, -1,  4, 0, {{ 0, 0, 0}, {20,108, -96}}},
        {20, -4, -5, 1, {{ 0, 0, 0}, {16,125,-110}}},
        {ALLOWANCE_TILL_OPEN, -6, -9, 1, {{ 0, 0, 0}, {11,120,-141}}},
        {49, -3,  2, 0, {{26,20,78}, { 6,113,-110}}},
        {68,  1,  4, 0, {{ 0, 0, 0}, { 4,107,-100}}}
    }
};

AllowanceFace rig_allowance(const RigData *r, RigMatrix *pose, int who, int line, float f)
{
    bool pearl = who == PEARL;
    const TalkPose (*lines)[5] = pearl ? pearl_lines : krabs_lines;
    const TalkPose idle = {0};
    const TalkPose *a = line ? &lines[line-1][4] : &idle, *b = lines[line];
    float start = 0;
    while (b < lines[line]+4 && f >= b->tick) {
        start = b->tick;
        a = b++;
    }
    float t = fminf(1,(f-start)/(b->tick-start));
    t = t*t*(3-2*t);
    rig_sample(r,0,f,pose);
    for (int i = 0; i < 2; ++i) {
        int chain[] = {rig_joint(r,i ? "BN_SHOULDER_R" : "BN_SHOULDER_L"),
                       rig_joint(r,i ? "BN_ELBOW_R" : "BN_ELBOW_L"),
                       rig_joint(r,i ? "BN_WRIST_R" : "BN_WRIST_L"),-1};
        float angles[3];
        for (int k = 0; k < 3; ++k)
            angles[k] = (a->arm[i][k]+t*(b->arm[i][k]-a->arm[i][k]))*DEG2RAD;
        bend_arm(pose,chain,angles);
    }
    // Signed syllable peaks: a shorter opening for the unstressed sounds.
    static const int syllables[ALLOWANCE_LINES][13] = {
        {5,-10,17,-21,26,-30,37,43,-47,-53,58,-62},
        {5,13,-17,21,26,-32,37,47,-52,57},
        {4,10,20,-24,29,34,-41,46,51,57,-62},
        {5,-10,15,-19,-23,28,37,-41,46,-51,56}
    };
    float open = 0;
    if (pearl == !(line%2)) {
        for (int i = 0; syllables[line][i]; ++i) {
            float peak = syllables[line][i];
            open = fmaxf(open,accent(f,fabsf(peak),5)*(peak > 0 ? 1 : .58f));
        }
    } else if (line == 0) open = .5f*accent(f,31,9); // His little gasp at "double".
    static const int blink[ALLOWANCE_LINES][2] = {{13,27},{61,41},{10,44},{57,34}};
    float shut = blink[line][!pearl];
    bool closed = (f >= shut && f < shut+4) ||
                  (f > 90 && fmodf(f+(pearl ? 12 : 48),pearl ? 133 : 157) < 3);
    float lean = (a->lean+t*(b->lean-a->lean))*DEG2RAD;
    float chin = (a->chin+t*(b->chin-a->chin)+1.4f*open)*DEG2RAD;
    float look = a->look_down+t*(b->look_down-a->look_down);
    RigMatrix *head = &pose[rig_joint(r,"BN_HEAD")];
    RigMatrix *eye = &pose[rig_joint(r,pearl ? "BN_EYES_OPEN" : "BN_EYEOPEN")];
    eye->m[2][3] = head->m[2][3]+(closed ? -.65f : pearl ? .032f : .088f);
    // Keep the eye on its painted lid and the feet on their original marks.
    // The stalks draw in as he peers down and straighten with his answer.
    float height = pearl ? 1 : 1-.08f*look+.025f*open;
    float x = head->m[0][3], y = head->m[1][3];
    incline(eye,x,y,cosf(chin-lean),sinf(chin-lean),height);
    incline(head,x,y,cosf(chin-lean),sinf(chin-lean),height);
    float c = cosf(lean), s = sinf(lean);
    for (int i = 0; i < r->bones; ++i) {
        const char *name = r->names[i];
        if (strstr(name,"THIGH") || strstr(name,"KNEE") || strstr(name,"FOOT") || strstr(name,"TOE"))
            continue;
        incline(&pose[i],0,2.3f,c,s,1);
    }
    bool grin = !pearl && ((line == 1 && (f < 34 || f >= 62)) ||
                           (line == 2 && f < 14) || (line == 3 && f >= 60));
    return (AllowanceFace){open,look,grin};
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

// The two competitors take turns scooping, flipping and catching a patty.
void rig_cook(const RigData *r, RigMatrix *pose, int who, float f)
{
    float scoop = accent(f,9,9), flip = accent(f,18,8), land = accent(f,42,7);
    float tilt = -.13f*scoop+.12f*flip-.09f*land;
    float lift = accent(f,26,16);
    for (int i = 0; i < r->bones; ++i) {
        RigMatrix *m = &pose[i];
        incline(m,0,0,cosf(tilt),sinf(tilt),1-.07f*scoop+.05f*flip-.05f*land);
        if (strstr(r->names[i],"PUPIL") || strstr(r->names[i],"EYES_LEFT") ||
            strstr(r->names[i],"EYES_RIGHT")) m->m[1][3] += .11f*lift;
    }
    if (who == NEPTUNE)
        gesture(r,pose,false,1.14f+.42f*flip-.28f*land);
    else gesture(r,pose,true,.98f+.48f*flip-.32f*land);
}

// A gift has its own expression and weight shifts. The reach dips forward,
// the eyes squeeze shut on each sniff, then the back foot kicks up on the hop.
void rig_receive(const RigData *r, RigMatrix *pose, int who, float f, bool perfume)
{
    bool bob = who == SPONGEBOB, puff = who == PUFF;
    float catch = accent(f,11,10), look = accent(f,19,10);
    float inhale = perfume ? accent(f,43,12) : accent(f,31,9)+.85f*accent(f,44,8);
    float spritz = perfume ? accent(f,SPRITZ_TICK+3,7) : 0;
    float dip = accent(f,53,6), spring = accent(f,61,8), land = accent(f,70,6);
    float delight = accent(f,64,16), nod = accent(f,78,9);
    float tilt = -.14f*catch + .08f*look - .18f*inhale + .15f*spritz +
                 .14f*delight - .11f*nod;
    float stretch = 1-.10f*catch + .055f*look - .06f*inhale - .13f*dip +
                    .055f*spring - .11f*land - .045f*nod;
    float hop = (bob ? 1.24f : puff ? .55f : who == DAVE ? .95f : .76f)*spring;
    float hip = bob ? 2.4f : 2.55f;
    // Keep the planted feet still while the upper body bends at the hip.
    // The full rig leaves the ground together for the delighted skip.
    raise_leg(r,pose,false,-.64f*spring);
    raise_leg(r,pose,true,.36f*spring);
    if (bob || puff)
        gesture(r,pose,false,-.4f*catch+.35f*inhale-1.6f*delight-.4f*spring);
    else gesture(r,pose,true,.75f*catch+.55f*look+.95f*inhale+1.35f*delight);
    bool closed = (perfume ? f >= 32 && f < 48 : (f >= 27 && f < 35) || (f >= 41 && f < 47))
                  || (f >= 68 && f < 72);
    for (int j = 0; j < r->bones; ++j) {
        const char *name = r->names[j];
        RigMatrix *m = &pose[j];
        if (!strstr(name,"THIGH") && !strstr(name,"KNEE") && !strstr(name,"FOOT") && !strstr(name,"TOE"))
            incline(m,0,hip,cosf(tilt),sinf(tilt),1);
        incline(m,0,0,1,0,stretch);
        m->m[1][3] += hop;
        if (puff && !strcmp(name,"BN_EYEOPEN")) m->m[2][3] = closed ? -.5f : .26f;
        if (!strcmp(name,"BN_EYE_CLOSED") || !strcmp(name,"BN_EYES_CLOSED"))
            m->m[2][3] = closed ? .53f : -.6f;
        if (bob && !strcmp(name,"BN_MOUTH_SMILE")) m->m[2][3] = delight > .1f ? -.36f : .25f;
        if (bob && !strcmp(name,"BN_MOUTH_OPEN")) m->m[2][3] = delight > .1f ? .3f : -.4f;
        if (bob && (!strcmp(name,"BN_EYES_RIGHT") || !strcmp(name,"BN_EYES_LEFT"))) {
            m->m[0][3] += .12f*(catch+look);
            m->m[1][3] -= .15f*(catch+look);
        }
    }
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

// The critic stands with his feet planted. Lean from the hip, then tilt his head
// a little further. The near fin goes to his chin, the far one holds the board.
void rig_critic(const RigData *r, RigMatrix *pose, CriticPose p)
{
    int far[] = {rig_joint(r,"BN_SHOULDER_R"),rig_joint(r,"BN_ELBOW_R"),-1,-1};
    int near[] = {rig_joint(r,"BN_SHOULDER_L"),rig_joint(r,"BN_ELBOW_L"),-1,-1};
    int hip = rig_joint(r,"BN_HIP"), head = rig_joint(r,"BN_HEAD");
    float chin = p.up*(1-p.notes);
    float think[] = {75*DEG2RAD*chin,115*DEG2RAD*chin,0};
    float hold[] = {14*DEG2RAD*p.notes,88*DEG2RAD*p.notes,0};
    bend_arm(pose,near,think);
    bend_arm(pose,far,hold);
    pose[near[1]].m[2][3] += .14f*chin;
    float nod = (17*p.up-17*p.down-9*p.notes*(1-p.up))*DEG2RAD;
    float lean = (6*p.up*(1-p.notes)-9*p.down-2*p.notes)*DEG2RAD;
    float x = pose[head].m[0][3], y = pose[head].m[1][3];
    incline(&pose[head],x,y,cosf(nod),sinf(nod),1);
    x = pose[hip].m[0][3];
    y = pose[hip].m[1][3];
    for (int i = 0; i < r->bones; ++i) {
        const char *name = r->names[i];
        if (strstr(name,"THIGH") || strstr(name,"KNEE") || strstr(name,"FOOT") || strstr(name,"TOE")) continue;
        incline(&pose[i],x,y,cosf(lean),sinf(lean),1);
    }
}

// Painted fingertips on the idle meshes, in the same cast units as the walk.
// The turns open the right arm from each character's own resting stance.
typedef struct {
    int tip, count;
    float scale, shoulder, elbow;
} DeedHand;

static const DeedHand deed_hands[RESIDENT_COUNT] = {
    [MAN_RAY]       = {  86,4,10.4f,  0,  0},
    [KRABS]         = { 128,1, 8.2f,-23,102},
    [SPONGEBOB]     = {  89,4,10.8f, 45,116},
    [DAVE]          = { 384,1,12.1f, 85,  0},
    [PATRICK]       = {  34,1, 9.8f, 18, 80},
    [SQUIDWARD]     = {  72,2,11.6f, 79, 20},
    [SANDY]         = {  88,4,10.4f, 44, 25},
    [JUDY]          = { 266,1,11.5f, 77,  0},
    [HARRY]         = { 384,1,12.6f, 85,  0},
    [LARRY]         = { 125,1, 9.4f,  0, 24},
    [PUFF]          = {1010,1, 9.4f, -3, 74},
    [OFFICER_TALL]  = {  67,2,12.0f, 69, 50},
    [OFFICER_SHORT] = {  67,2,10.6f, 69, 50},
    [PEARL]         = {   0,1,10.4f, 27,107},
    [GENE]          = {  41,4,11.5f, 58, 38},
    [FRANK]         = { 178,1,12.6f, 85,  0},
    [MARTHA]        = { 266,1,11.5f, 77,  0},
    [TOMMY]         = { 384,1,12.1f, 85,  0},
    [BILL]          = { 238,1,12.6f, 85,  0},
    [SQUILLIAM]     = {  68,2,11.6f, 36, 46},
    [KEVIN]         = {  48,4,11.6f, 76,  5},
    [REG]           = { 895,1,10.8f, 40, 20},
    [JOHN]          = { 178,1,12.6f, 85,  0},
    [SUSIE]         = { 266,1,11.5f, 77,  0},
    [TYLER]         = { 384,1,12.1f, 85,  0},
    [SOPHIE]        = { 266,1,11.5f, 77,  0},
    [LENNY]         = { 238,1,12.6f, 85,  0},
    [BOB]           = { 384,1,12.1f, 85,  0}
};

bool good_deed_neighbor(int who)
{
    return (unsigned)who < RESIDENT_COUNT && who != MAN_RAY && deed_hands[who].count;
}

static void deed_arm(const RigData *r, RigMatrix *pose, bool right, float upper, float lower, float wrist)
{
    int chain[] = {rig_joint(r,right ? "BN_SHOULDER_R" : "BN_SHOULDER_L"),
                   rig_joint(r,right ? "BN_ELBOW_R" : "BN_ELBOW_L"),
                   rig_joint(r,right ? "BN_WRIST_R" : "BN_WRIST_L"),
                   rig_joint(r,right ? "BN_FINGER_R" : "BN_FINGER_L")};
    float turns[] = {upper*DEG2RAD,lower*DEG2RAD,wrist*DEG2RAD};
    bend_arm(pose,chain,turns);
}

static void return_coin(const RigData *r, RigMatrix *pose, float f)
{
    float spot = accent(f,21,12), scoop = accent(f,DEED_SCOOP,13);
    float keep = accent(f,53,12), offer = fminf(1,1.8f*accent(f,70,20));
    float balk = accent(f,69,6), toss = accent(f,DEED_TOSS,7);
    float blush = fminf(1,1.35f*accent(f,101,17)), scratch = blush*sinf((f-96)*.92f);
    float lean = (-13*spot-48*scoop+9*keep-6*offer+10*balk+11*toss+8*blush)*DEG2RAD;
    float chin = (-13*spot+13*scoop-22*keep+7*offer+10*balk-19*blush)*DEG2RAD;
    // Inspect the coin, offer it twice, then scratch the back of the helmet.
    deed_arm(r,pose,true,20*scoop-21*keep+52*offer-28*balk-18*toss,
             40*scoop+102*keep+15*offer+39*balk+27*toss,0);
    deed_arm(r,pose,false,-46*scoop-24*offer-65*blush,-18*scoop-199*blush+8*scratch,0);
    int head = rig_joint(r,"BN_HEAD_HEAD"), hip = rig_joint(r,"BN_HIP");
    if (head < 0 || hip < 0) return;
    float hx = pose[head].m[0][3], hy = pose[head].m[1][3];
    float x = pose[hip].m[0][3], y = pose[hip].m[1][3];
    float squat = .25f*scoop+.055f*spot+.04f*balk;
    for (int j = 0; j < r->bones; ++j) {
        const char *name = r->names[j];
        RigMatrix *m = &pose[j];
        if (strstr(name,"THIGH") || strstr(name,"KNEE") || strstr(name,"FOOT")) {
            incline(m,0,0,1,0,1-squat);
            continue;
        }
        if (!strcmp(name,"BN_HEAD_EYES")) {
            float blink = accent(f,46,3)+accent(f,96,3);
            incline(m,m->m[0][3],m->m[1][3],1,0,1-.86f*blink);
            m->m[1][3] -= .13f*(spot+keep+blush);
        }
        if (!strncmp(name,"BN_HEAD_",8)) incline(m,hx,hy,cosf(chin),sinf(chin),1);
        incline(m,x,y,cosf(lean),sinf(lean),1);
        m->m[1][3] -= y*squat;
    }
}

// Keep the poses and prop on one timeline. Sampling the stance at a fixed
// point prevents a wandering idle hand from pulling the coin off its mark.
static void deed_pose(const RigData *r, RigMatrix *pose, int who, float f)
{
    rig_sample(r,0,0,pose);
    if (who == MAN_RAY) {
        return_coin(r,pose,f);
        return;
    }
    float slip = accent(f,DEED_DROP,9), startle = accent(f,24,9);
    float peer = accent(f,42,18), recoil = accent(f,63,12);
    float take = accent(f,DEED_CATCH,15), hop = accent(f,101,9), nod = accent(f,111,8);
    float tilt = .10f*slip+.18f*startle-.20f*peer+.13f*recoil+.04f*take+.08f*hop-.13f*nod;
    float stretch = 1+.06f*startle-.08f*peer-.09f*take+.04f*hop-.08f*nod;
    float reach = .55f*slip+.92f*startle+.23f*peer+.32f*recoil+take+.34f*hop;
    DeedHand h = deed_hands[who];
    deed_arm(r,pose,true,h.shoulder*reach,h.elbow*reach,who == KRABS ? -50*reach : 0);
    // Patrick's idle already has one arm up. Lower it before the double take.
    deed_arm(r,pose,false,(who == PATRICK ? 105 : 0)-64*startle-27*recoil-80*hop,0,0);
    raise_leg(r,pose,false,-.62f*startle-.81f*hop);
    raise_leg(r,pose,true,.33f*hop);
    // A small step back on the startle, then hop forward with the coin.
    float step = .85f*fminf(1,1.8f*accent(f,61,46));
    for (int j = 0; j < r->bones; ++j) {
        incline(&pose[j],0,0,cosf(tilt),sinf(tilt),stretch);
        pose[j].m[0][3] -= step;
        pose[j].m[1][3] += .42f*startle+.72f*hop;
    }
}

Vector2 good_deed_hand(const RigData *r, int who, float f)
{
    if (!r || (unsigned)who >= RESIDENT_COUNT || !r->clips[0].count) return (Vector2){0};
    DeedHand h = deed_hands[who];
    if (!h.count || h.tip+h.count > r->vertices) return (Vector2){0};
    RigMatrix pose[48];
    deed_pose(r,pose,who,f);
    Vector2 hand = {0};
    for (int i = h.tip; i < h.tip+h.count; ++i) {
        const RigVertex *v = &r->points[i];
        const RigMatrix *m = &pose[v->joints[0]];
        for (int k = 0; k < 4; ++k) {
            hand.x += m->m[0][k]*v->local[0][k];
            hand.y -= m->m[1][k]*v->local[0][k];
        }
    }
    hand.x *= h.scale/h.count;
    hand.y *= h.scale/h.count;
    if (who == OFFICER_SHORT) hand.x *= 1.24f;
    if (is_officer(who)) hand.x += .25f*h.scale;
    return hand;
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
    bool deed = g->encounters.kind == GOOD_DEED && street_reaction(g,who);
    if (deed) {
        float f = GOOD_DEED_TICKS-g->encounters.left+g->clock.remainder;
        float weight = 1-accent(f,0,6)-accent(f,GOOD_DEED_TICKS,10);
        RigMatrix action[48];
        deed_pose(r,action,who,f);
        for (int i = 0; i < r->bones; ++i)
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 4; ++k)
                    pose[i].m[j][k] += weight*(action[i].m[j][k]-pose[i].m[j][k]);
        if (who == MAN_RAY) return;
        face = f < DEED_CATCH ? FACE_CURIOUS :
               who == SQUIDWARD ? FACE_NORMAL : FACE_HAPPY;
    } else if (bubble_rider(g,who)) {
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
        face = f < 52 || f > 101 ? FACE_CURIOUS :
               who == SQUIDWARD ? FACE_ANNOYED : FACE_HAPPY;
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
        if (g->encounters.kind == STREET_STUMBLE)
            face = g->encounters.lead == who ? FACE_ANNOYED : FACE_CURIOUS;
        else face = who == SQUIDWARD ? FACE_CURIOUS : FACE_HAPPY;
    }
    bool happy = face == FACE_HAPPY, curious = face == FACE_CURIOUS;
    bool annoyed = face == FACE_ANNOYED;
    bool fish = who == DAVE || who == JUDY || who == HARRY || who == BILL || who == LENNY || is_household(who);
    bool torso = who == SPONGEBOB || who == PLANKTON || is_bot(who);
    int root = rig_joint(r,fish ? "BN_HIP" : torso ? "BN_BODY" : "BN_HEAD");
    if (root < 0) return;
    RigMatrix head = pose[root];
    float x = head.m[0][3], y = head.m[1][3];
    if (who == GENE && curious && !bubble_rider(g,who) && !street_reaction(g,who)) {
        // The critic rests his near fin on his chin for a moment. Bring
        // the forearm in front of the bow tie without disturbing his stride.
        float left = g->moods[who].left-g->clock.remainder;
        float reach = fminf(1,1.3f*accent(left,15,15));
        int arm[] = {rig_joint(r,"BN_SHOULDER_L"),rig_joint(r,"BN_ELBOW_L"),-1,-1};
        if (reach > 0 && arm[0] >= 0 && arm[1] >= 0) {
            float turns[] = {75*DEG2RAD*reach,115*DEG2RAD*reach,0};
            bend_arm(pose,arm,turns);
            pose[arm[1]].m[2][3] += .14f*reach;
        }
    }
    if (who == NEPTUNE) {
        // The royal face has separate brow, pupil, moustache and beard
        // drawings. Move them together without replacing the clip's blink.
        float tilt = curious ? .13f : annoyed ? -.09f : happy ? .05f : 0;
        for (int i = 0; i < r->bones; ++i) {
            const char *name = r->names[i];
            if (i == root || strstr(name,"MOUTH") || strstr(name,"EYES"))
                incline(&pose[i],x,y,cosf(tilt),sinf(tilt),1);
            if (strstr(name,"BROWS")) pose[i].m[1][3] += curious ? .16f : annoyed ? -.11f : 0;
            if (happy && strstr(name,"MOUTH")) pose[i].m[2][3] = head.m[2][3]+.25f;
        }
        return;
    }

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
        tilt *= deed ? 0 : .64f;
        stretch = 1+(stretch-1)*(deed ? 0 : .65f);
    }
    float c = cosf(tilt), s = sinf(tilt);
    if (who == SQUIDWARD || who == SQUILLIAM) {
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
        } else if (who == SQUIDWARD || who == SQUILLIAM) {
            // A sideways glance under heavy lids. Keep the clip's blink.
            if (!strcmp(name,"BN_EYES_PUPILS")) {
                m->m[0][3] += curious ? -.10f : annoyed ? -.08f : 0;
                m->m[1][3] += curious ? .03f : 0;
            } else if (!blink && !strcmp(name,"BN_EYES_UPLIDS")) {
                m->m[1][3] += curious ? .045f : annoyed ? -.085f : happy ? .07f : 0;
            }
        } else if (eye) {
            // Krabs, Larry, Sandy, Pearl, Kevin and Reg have closed lids painted
            // under the open eyes. Patrick and the plain fish use the reverse.
            bool open = !strcmp(name,"BN_EYEOPEN") ||
                        ((who == PEARL || who == REG) && !strcmp(name,"BN_EYES_OPEN"));
            if (open) {
                if (blink) m->m[2][3] -= .65f;
                else {
                    m->m[2][3] = head.m[2][3]+(who == KRABS ? .088f :
                                               who == LARRY || who == REG ? .135f : .032f);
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
