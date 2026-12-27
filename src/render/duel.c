#include "render/duel.h"

#include <math.h>
#include <string.h>

#define PI_F 3.14159265f

// The recording lasts 90 ticks. Playing it at 1, 1.2, 1.5 and 1.8 times its
// speed gives the four rounds.
const DuelPlan duel_show = {
    .ready = 45, .phrase = {90,75,60,50}, .rest = 6, .bow = {48,48,54,60},
    .together = 200, .hush = 45, .note = 105, .speechless = 60, .thanks = 66, .part = 30
};

// Eight attacks in the recording, in ticks. draw_clarinet uses the same ones.
static const int onsets[DUEL_ATTACKS] = {0,9,15,27,31,46,53,63};
enum { PHRASE = 90, BEATS = 1+3*DUEL_ROUNDS+6 };

/* ---- the course of the show ---------------------------------------------- */

static DuelMoment beat(const DuelPlan *p, int i)
{
    int round = (i-1)/3;
    if (i <= 0) return (DuelMoment){DUEL_READY,0,0,p->ready};
    if (round < DUEL_ROUNDS) switch ((i-1)%3) {
        case 0: return (DuelMoment){DUEL_FIRST,round,0,p->phrase[round]+p->rest};
        case 1: return (DuelMoment){DUEL_ANSWER,round,0,p->phrase[round]};
        default: return (DuelMoment){DUEL_BOW,round,0,p->bow[round]};
    }
    const int last[] = {p->together,p->hush,p->note,p->speechless,p->thanks,p->part};
    int k = i-1-3*DUEL_ROUNDS;
    if (k >= 6) return (DuelMoment){DUEL_OVER,DUEL_ROUNDS-1,0,0};
    return (DuelMoment){(DuelBeat)(DUEL_TOGETHER+k),DUEL_ROUNDS-1,0,last[k]};
}

int duel_length(const DuelPlan *plan)
{
    float sum = 0;
    for (int i = 0; i < BEATS; ++i) sum += beat(plan,i).length;
    return (int)sum;
}

static DuelMoment locate(const DuelPlan *plan, float frame, int *index)
{
    frame = fmaxf(0,frame);
    for (int i = 0; i < BEATS; ++i) {
        DuelMoment m = beat(plan,i);
        if (frame < m.length) {
            m.at = frame;
            if (index) *index = i;
            return m;
        }
        frame -= m.length;
    }
    if (index) *index = BEATS;
    DuelMoment over = beat(plan,BEATS);
    over.at = frame;
    return over;
}

DuelMoment duel_moment(const DuelPlan *plan, float frame) { return locate(plan,frame,NULL); }

float duel_attack(int i, float length) { return onsets[i]*length/PHRASE; }

// Squilliam puts his clarinet down before the finale is over.
#define GIVES_UP .86f

int duel_attacks(const DuelPlan *plan, DuelAttack out[DUEL_BREATHS])
{
    int n = 0;
    float start = 0;
    for (int i = 0; i < BEATS; ++i) {
        DuelMoment m = beat(plan,i);
        float phrase = plan->phrase[m.round];
        if (m.beat == DUEL_FIRST || m.beat == DUEL_ANSWER) {
            for (int k = 0; k < DUEL_ATTACKS; ++k)
                out[n++] = (DuelAttack){m.beat == DUEL_FIRST ? DUEL_HOST : DUEL_RIVAL,m.beat,m.round,k,
                                        start+duel_attack(k,phrase)};
        } else if (m.beat == DUEL_TOGETHER) {
            for (int side = 0; side < DUEL_PLAYERS; ++side)
                for (int k = 0; k < DUEL_REPEATS*DUEL_ATTACKS; ++k) {
                    float at = (k/DUEL_ATTACKS+.5f*side)*phrase+duel_attack(k%DUEL_ATTACKS,phrase);
                    if (at < m.length*(side == DUEL_RIVAL ? GIVES_UP : 1))
                        out[n++] = (DuelAttack){(DuelSide)side,m.beat,m.round,k,start+at};
                }
        } else if (m.beat == DUEL_NOTE)
            out[n++] = (DuelAttack){DUEL_HOST,m.beat,m.round,0,start+DUEL_BREATH*m.length};
        start += m.length;
    }
    return n;
}

int duel_clean_ticks(const DuelPlan *plan) { return (int)roundf((1-DUEL_BREATH)*plan->note); }

bool duel_sound(const DuelPlan *plan, DuelSide side, float frame, DuelSound *out)
{
    const float flat = .97f; // Squidward never quite gets there.
    DuelMoment m = duel_moment(plan,frame);
    float phrase = plan->phrase[m.round], start = frame-m.at;
    if (frame < 0 || frame >= duel_length(plan)) return false;
    if (m.beat == (side == DUEL_HOST ? DUEL_FIRST : DUEL_ANSWER)) {
        *out = (DuelSound){(int)roundf(start),PHRASE/phrase*(side == DUEL_HOST ? flat : 1),false};
        return true;
    }
    if (m.beat == DUEL_TOGETHER) {
        float at = m.at-.5f*side*phrase;
        if (at < 0 || (side == DUEL_RIVAL && m.at >= GIVES_UP*m.length)) return false;
        *out = (DuelSound){(int)roundf(frame-at+phrase*floorf(at/phrase)),PHRASE/phrase,false};
        return true;
    }
    if (m.beat != DUEL_NOTE || side != DUEL_HOST || m.at < DUEL_BREATH*m.length) return false;
    *out = (DuelSound){(int)roundf(start+DUEL_BREATH*m.length),1,true};
    return true;
}

/* ---- what each of them does ---------------------------------------------- */

// Degrees and model units. Leaning back is positive, whichever way he faces.
typedef struct {
    float play;      // Frame of the playing take.
    float bow;       // Frame of the bowing take. At 0 he stands with the clarinet ready.
    float reed;      // From ready, 0, to his lips, 1.
    float lean, chin;
    float dip, hop;  // Bent knees, both feet off the ground.
    float tap, kick; // Toes of the near foot up, the far leg swung back.
    float open;      // Eyes: 0 shut, 1 as drawn, more is wide open.
    float brow;      // One end of the eyelids and Squilliam's unibrow up.
    float glance;    // Pupils towards the rival.
    float cheeks;
    float turn;      // Full turns on the spot.
    float limp;      // Arms hanging down.
    float gape, smile;
    float size;      // Clarinet, 0 while it's put away.
    float away;      // Back to his own idle pose.
} Stance;

static float mix(float a, float b, float t) { return a+(b-a)*t; }

static float ease(float t, float start, float end)
{
    float u = fmaxf(0,fminf(1,(t-start)/(end-start)));
    return u*u*(3-2*u);
}

// Up and down again within radius ticks of the middle.
static float swell(float t, float middle, float radius)
{
    float u = fmaxf(0,1-fabsf(t-middle)/radius);
    return u*u*(3-2*u);
}

// A quick push at every attack that dies away again. The sway goes left and right in turn.
static float push(float t, float length, float *sway)
{
    float best = 0;
    *sway = 0;
    for (int i = 0; i < DUEL_ATTACKS; ++i) {
        float age = t-duel_attack(i,length);
        if (age < 0) break;
        float x = age/(1.4f+1.4f*length/PHRASE), hit = x*expf(1-x);
        best = fmaxf(best,hit);
        *sway += i%2 ? -hit : hit;
    }
    return best;
}

static Stance ready(void) { return (Stance){.play=7,.open=1,.cheeks=1,.size=1}; }

// Knees locked, counting under his breath. The foot keeps its own time, and in
// the last rounds he trembles with effort.
static Stance stiff(int round, float t, float length)
{
    Stance s = ready();
    float sway, hit = push(t,length,&sway);
    s.reed = 1-ease(t,length-3,length+3);
    s.play = 7+(1.2f+.9f*round)*hit;
    s.lean = -4+(1.7f+1.1f*round)*sway;
    s.chin = -5*hit;
    s.dip = .05f+(.05f+.045f*round)*hit;
    s.tap = 16*swell(fmodf(t,11.5f),6,4);
    // In the first round he peeks across to see whether it impresses anyone.
    s.open = round ? 0 : .85f*swell(t,length*.62f,8);
    s.cheeks = 1+.13f*hit;
    if (round == 2) {
        // Loses his balance on the way out of the phrase.
        float slip = swell(t,length*.86f,9);
        s.lean += 15*slip;
        s.kick = 26*slip;
        s.open = 1.3f*slip;
    }
    if (round == 3) {
        s.lean += 1.1f*sinf(t*2.9f)+13*ease(t,length*.55f,length*.8f)*(1-ease(t,length-3,length+6));
        s.play += 9*ease(t,length*.55f,length*.8f);
        s.dip *= 1.3f;
    }
    return s;
}

// The whole body carries the phrase. One brow stays up, for Squidward.
static Stance easy(int round, float t, float length)
{
    Stance s = ready();
    float sway, hit = push(t,length,&sway), u = t/length;
    float sways = round < 2 ? 2 : 3, turn = fmodf(u*sways,1);
    float back = .5f-.5f*cosf(2*PI_F*turn);
    float finish = ease(u,.76f,.95f);
    s.reed = 1;
    s.play = 7+20*fmodf(u*sways,2);
    s.play = mix(s.play,21,finish*(round > 0));
    s.lean = (3+2.4f*round)*back+(4+4*round)*finish;
    s.chin = 3*back;
    s.dip = (.10f+.035f*round)*(1-back)*(1-finish);
    s.kick = round < 2 ? 0 : (round == 2 ? 34 : 24)*ease(u,.5f,.7f);
    s.tap = round == 1 ? 14*(1-back) : 0;
    s.open = .62f;
    s.brow = 13;
    s.glance = 1;
    s.cheeks = 1+.07f*hit;
    if (round == 3) s.turn = ease(u,.2f,.56f);
    return s;
}

static Stance smug(int round, float t, float length)
{
    Stance s = ready();
    float u = t/length;
    s.lean = 3;
    s.brow = 9+5*swell(u,.6f,.3f);
    s.open = .85f;
    s.glance = 1;
    s.chin = 2;
    if (round == 1) s.chin += 5*sinf(2*PI_F*u*2)*swell(u,.5f,.5f); // Tut, tut.
    if (round == 2) { // Bored already.
        float nap = swell(u,.5f,.42f);
        s.open = mix(.85f,.12f,nap);
        s.chin += 9*nap;
    }
    if (round == 3) s.open = 1+.18f*ease(u,.5f,.8f); // That was nearly good.
    s.tap = round < 3 ? 13*swell(fmodf(t,18),9,6) : 0;
    return s;
}

static Stance sour(int round, float t, float length)
{
    Stance s = ready();
    float u = t/length;
    s.lean = -5;
    s.open = .72f;
    s.glance = .6f;
    s.chin = -3;
    s.tap = (15+3*round)*swell(fmodf(t,9),4.5f,4);
    if (round == 1) { // Rolls his eyes.
        s.chin = 8*swell(u,.55f,.35f);
        s.open = 1+.15f*swell(u,.55f,.35f);
        s.glance = mix(.6f,-1.4f,swell(u,.55f,.35f));
    }
    if (round == 2) s.lean += .9f*sinf(t*2.6f); // Grinds his teeth.
    if (round == 3) s.open = mix(.72f,1.25f,swell(u,.42f,.24f)); // A pirouette, too?
    return s;
}

static Stance bow(int round, float t, float length)
{
    Stance s = ready();
    float u = t/length;
    if (round < 2) {
        // A nod of the shoulders first, half the supplied bow after that.
        float depth = round ? 21 : 18;
        s.bow = depth*ease(u,.05f,.38f)*(1-ease(u,.6f,.98f));
    } else s.bow = 59.f*u;
    s.open = .8f;
    s.brow = 8*(1-swell(u,.5f,.4f));
    if (round == 3) s.kick = 30*swell(u,.5f,.36f);
    return s;
}

static Stance fume(int round, float t, float length)
{
    Stance s = sour(0,t,length);
    float stomp = swell(t,length*.34f,5)+swell(t,length*.64f,5);
    s.tap = 0;
    s.dip = .07f*round*stomp;
    s.chin = -4-3*stomp;
    s.lean = -6-round;
    s.open = .6f;
    return s;
}

// From a duet into a frenzy: deeper knees, further back, on one leg, in the air.
static Stance carried_away(float t, float length, float phrase)
{
    Stance s = ready();
    float u = t/length, wild = ease(u,.18f,.92f), rate = phrase/6;
    float phase = t/rate, step = fmodf(phase,2), bounce = fabsf(sinf(PI_F*phase));
    s.reed = 1;
    s.play = mix(7+3*bounce,17+5*bounce,wild);
    s.lean = mix(-4,13,wild)+(3+8*wild)*sinf(PI_F*phase*.5f);
    s.chin = 6*wild*bounce;
    s.dip = (.08f+.24f*wild)*(1-bounce);
    s.hop = .42f*wild*wild*bounce;
    s.kick = 46*wild*(step < 1 ? sinf(PI_F*step) : 0);
    s.tap = 24*wild*(step >= 1 ? sinf(PI_F*(step-1)) : 0);
    s.open = 0;
    s.cheeks = 1+(.06f+.12f*wild)*bounce;
    s.turn = ease(u,.62f,.74f);
    return s;
}

// He's still at ease at first. Then he watches, plays less and stops.
static Stance outplayed(float t, float length)
{
    float u = t/length;
    Stance s = easy(0,fmodf(t,60),60), look = smug(3,t,length);
    s.play = 7+20*fmodf(t/45,2);
    s.lean = 4*(.5f-.5f*cosf(2*PI_F*t/45));
    float doubt = ease(u,.52f,.84f);
    s.open = mix(s.open,1.12f,doubt);
    s.brow = mix(s.brow,4,doubt);
    s.lean = mix(s.lean,5,doubt);
    s.dip = mix(s.dip,0,doubt);
    s.play = mix(s.play,7,doubt);
    s.reed = 1-ease(u,GIVES_UP,GIVES_UP+.1f);
    s.chin = mix(s.chin,look.chin,doubt);
    return s;
}

static Stance breathe(float t, float length)
{
    Stance s = ready();
    float u = t/length, pant = swell(u,.14f,.14f)+.8f*swell(u,.4f,.13f);
    float air = ease(u,.55f,.92f);
    s.lean = mix(-7,4,air)-3*pant;
    s.dip = .12f*(1-air)+.05f*pant;
    s.chin = mix(-8,5,air);
    s.open = mix(1.25f,.1f,ease(u,.5f,.8f));
    s.reed = ease(u,.72f,.98f);
    s.cheeks = 1+.08f*air;
    return s;
}

// Everything that made him look ridiculous is gone. He simply plays.
static Stance pure(float t, float length)
{
    Stance s = ready();
    float up = ease(t,0,length*.22f);
    s.reed = 1;
    s.play = mix(7,21,up);
    s.lean = 9*up+1.2f*sinf(t*.07f)*up;
    s.chin = 4*up;
    s.open = 0;
    s.cheeks = 1.06f;
    return s;
}

// He doesn't believe his ears. The clarinet sinks, and so does his jaw.
static Stance speechless(float t, float length)
{
    Stance s = ready();
    float struck = ease(t,length*.04f,length*.16f);
    s.open = 1+.42f*struck;
    s.brow = 6*(1-struck);
    s.lean = 6*struck-2*ease(t,length*.3f,length*.7f);
    s.chin = 3*struck;
    s.limp = ease(t,length*.18f,length*.5f);
    s.gape = ease(t,length*.12f,length*.3f);
    s.glance = 1;
    return s;
}

// Was that me? And then his smile, a rare one.
static Stance proud(float t, float length)
{
    Stance s = ready();
    float u = t/length;
    s.open = 1+.3f*swell(u,.3f,.3f);
    s.chin = -5*swell(u,.32f,.26f)+4*ease(u,.6f,.9f); // Down at the clarinet, up again.
    s.lean = 4*ease(u,.55f,.9f);
    s.smile = ease(u,.5f,.58f);
    return s;
}

static Stance act(const DuelPlan *plan, DuelSide side, DuelMoment m)
{
    bool host = side == DUEL_HOST;
    int r = m.round;
    float t = m.at, length = fmaxf(1,m.length);
    Stance s = ready();
    switch (m.beat) {
    case DUEL_READY:
        s.away = 1-ease(t,length*.1f,length*.5f);
        s.size = ease(t,length*.22f,length*.45f)+.16f*swell(t,length*.5f,length*.12f);
        s.lean = host ? -3 : 3;
        s.brow = host ? 0 : 9;
        break;
    case DUEL_FIRST: return host ? stiff(r,t,plan->phrase[r]) : smug(r,t,plan->phrase[r]);
    case DUEL_ANSWER: return host ? sour(r,t,length) : easy(r,t,length);
    case DUEL_BOW: return host ? fume(r,t,length) : bow(r,t,length);
    case DUEL_TOGETHER: return host ? carried_away(t,length,plan->phrase[DUEL_ROUNDS-1]) : outplayed(t,length);
    case DUEL_HUSH:
        if (host) return breathe(t,length);
        s = smug(3,length,length);
        s.brow = 12;
        break;
    case DUEL_NOTE:
        // The note needs a moment to reach him.
        return host ? pure(t,length) : speechless(t-.12f*length,length*1.3f);
    case DUEL_SPEECHLESS: return host ? proud(t,length) : speechless(length*4,length);
    case DUEL_THANKS:
        if (!host) return speechless(length*4,length);
        s.bow = 59.f*t/length;
        s.smile = 1;
        break;
    case DUEL_PART:
    case DUEL_OVER: {
        float gone = m.beat == DUEL_OVER ? 1 : ease(t,length*.35f,length*.85f);
        if (!host) s = speechless(200,40);
        s.smile = host;
        s.gape *= 1-gone;
        s.open = mix(s.open,1,gone);
        s.limp *= 1-gone;
        s.away = gone;
        s.size = 1-ease(gone,.1f,.7f);
        break;
    }
    }
    return s;
}

// Every beat starts out of the one before, so no pose ever jumps.
static Stance stance(const DuelPlan *plan, DuelSide side, float frame)
{
    int i;
    DuelMoment now = locate(plan,frame,&i);
    Stance to = act(plan,side,now);
    if (!i) return to;
    DuelMoment past = beat(plan,i-1);
    // After the clean note he takes his time.
    float over = side == DUEL_HOST && now.beat == DUEL_SPEECHLESS ? 24 : 8;
    over = fminf(over,.3f*fminf(past.length,now.length ? now.length : past.length));
    if (now.at >= over) return to;
    past.at = past.length+now.at;
    Stance from = act(plan,side,past), s;
    float t = ease(now.at,0,over);
    const float *a = (const float *)&from, *b = (const float *)&to;
    float *c = (float *)&s;
    for (size_t k = 0; k < sizeof s/sizeof *c; ++k) c[k] = mix(a[k],b[k],t);
    // A full turn is no turn, and the bow ends where it began.
    s.turn = to.turn;
    if (from.bow > 50) s.bow = to.bow;
    return s;
}

/* ---- the puppet ---------------------------------------------------------- */

static const struct { int play, bow; } takes[DUEL_PLAYERS] = {
    [DUEL_HOST] = {2,3}, [DUEL_RIVAL] = {7,8}
};

static bool leg(const char *name)
{
    return strstr(name,"THIGH") || strstr(name,"KNEE") || strstr(name,"FOOT") || strstr(name,"TOE");
}

// Turn a joint in the screen plane about a point, and take it along by (dx,dy).
static void turn(RigMatrix *m, float x, float y, float radians, float dx, float dy)
{
    float c = cosf(radians), s = sinf(radians);
    m->m[0][3] -= x;
    m->m[1][3] -= y;
    for (int j = 0; j < 4; ++j) {
        float u = m->m[0][j], v = m->m[1][j];
        m->m[0][j] = c*u-s*v;
        m->m[1][j] = s*u+c*v;
    }
    m->m[0][3] += x+dx;
    m->m[1][3] += y+dy;
}

static float heading(const RigMatrix *a, const RigMatrix *b)
{
    return atan2f(b->m[1][3]-a->m[1][3],b->m[0][3]-a->m[0][3]);
}

static float span(const RigMatrix *a, const RigMatrix *b)
{
    return hypotf(b->m[0][3]-a->m[0][3],b->m[1][3]-a->m[1][3]);
}

// The hip moves by (dx,dy), the sole by lift. Thigh and shin keep their length.
static void bend_leg(const RigData *r, RigMatrix *pose, bool far, float dx, float dy, float lift,
                     float tap, float kick)
{
    RigMatrix *thigh = &pose[rig_joint(r,far ? "BN_THIGH_R" : "BN_THIGH_L")];
    RigMatrix *knee = &pose[rig_joint(r,far ? "BN_KNEE_R" : "BN_KNEE_L")];
    RigMatrix *foot = &pose[rig_joint(r,far ? "BN_FOOT_R" : "BN_FOOT_L")];
    RigMatrix *toe = &pose[rig_joint(r,far ? "BN_TOE_R" : "BN_TOE_L")];
    float a = span(thigh,knee), b = span(knee,foot);
    float hx = thigh->m[0][3], hy = thigh->m[1][3], kx = knee->m[0][3], ky = knee->m[1][3];
    float fx = foot->m[0][3], fy = foot->m[1][3]+lift;
    float x = fx-hx-dx, y = fy-hy-dy, d = hypotf(x,y), reach = a+b-.002f;
    float old_thigh = heading(thigh,knee), old_shin = heading(knee,foot);
    if (d > reach) { // Out of reach, so the heel comes along.
        x *= reach/d;
        y *= reach/d;
        d = reach;
    }
    float along = (a*a-b*b+d*d)/(2*d), out = sqrtf(fmaxf(0,a*a-along*along));
    float nx = hx+dx+(x*along-y*out)/d, ny = hy+dy+(y*along+x*out)/d; // Knees point forward.
    float ax = hx+dx+x, ay = hy+dy+y;
    turn(thigh,hx,hy,atan2f(ny-hy-dy,nx-hx-dx)-old_thigh,dx,dy);
    turn(knee,kx,ky,atan2f(ay-ny,ax-nx)-old_shin,nx-kx,ny-ky);
    float mx = ax-foot->m[0][3], my = ay-foot->m[1][3], px = foot->m[0][3], py = foot->m[1][3];
    turn(foot,px,py,tap,mx,my);
    turn(toe,px,py,tap,mx,my);
    if (!kick) return;
    RigMatrix *chain[] = {thigh,knee,foot,toe};
    // The shin trails behind the thigh.
    float cx = knee->m[0][3], cy = knee->m[1][3], street = toe->m[1][3]-.49f, back = 1.55f*kick;
    for (int i = 1; i < 4; ++i) turn(chain[i],cx,cy,-1.1f*kick,0,0);
    for (int i = 0; i < 4; ++i) turn(chain[i],hx+dx,hy+dy,-.45f*kick,0,0);
    // Dragged behind, the foot tilts until its tip, below and before the toe
    // joint, clears the street.
    float ox = foot->m[0][3], oy = foot->m[1][3];
    float tx = toe->m[0][3]-ox+.24f*cosf(back)-.49f*sinf(back);
    float ty = toe->m[1][3]-oy-.24f*sinf(back)-.49f*cosf(back);
    if (oy+ty >= street) return;
    float up = asinf(fmaxf(-1,(street-oy)/hypotf(tx,ty)))-atan2f(ty,tx);
    turn(foot,ox,oy,up,0,0);
    turn(toe,ox,oy,up,0,0);
}

// Point the arm's two halves in absolute directions, as far as weight goes.
static void hang(const RigData *r, RigMatrix *pose, bool far, float upper, float lower, float weight)
{
    const char *const near_arm[] = {"BN_SHOULDER_L","BN_ELBOW_L","BN_WRIST_L","BN_FINGER_L"};
    const char *const far_arm[] = {"BN_SHOULDER_R","BN_ELBOW_R","BN_WRIST_R","BN_FINGER_R","BN_HAND_CLARINET"};
    int chain[5], n = far ? 5 : 4;
    for (int i = 0; i < n; ++i) chain[i] = rig_joint(r,far ? far_arm[i] : near_arm[i]);
    const float aim[] = {upper,lower};
    for (int k = 0; k < 2; ++k) {
        float by = remainderf(aim[k]-heading(&pose[chain[k]],&pose[chain[k+1]]),2*PI_F)*weight;
        float x = pose[chain[k]].m[0][3], y = pose[chain[k]].m[1][3];
        for (int i = k; i < n; ++i) turn(&pose[chain[i]],x,y,by,0,0);
    }
}

// The face is made of cards on the head. Put one at (forward, up) with its
// distance to the viewer, all in the head's own frame.
static void card(const RigData *r, RigMatrix *pose, const char *name, float near, float forward,
                 float up, float wide, float high)
{
    int i = rig_joint(r,name);
    const RigMatrix *head = &pose[rig_joint(r,"BN_HEAD")];
    RigMatrix m = *head;
    for (int j = 0; j < 3; ++j) {
        m.m[j][3] += -near*head->m[j][0]-forward*head->m[j][1]+up*head->m[j][2];
        m.m[j][1] *= wide;
        m.m[j][2] *= high;
    }
    pose[i] = m;
}

static void face(const RigData *r, RigMatrix *pose, Stance s)
{
    // Shut and open come from the two supplied takes. Wide eyes squeeze the
    // lids, as when the men cheer, up to 1.42 for eyes that are all round.
    float open = fminf(1,s.open), wide = fmaxf(0,s.open-1);
    card(r,pose,"BN_EYES_UPLIDS",.0733f,.3803f-.0317f*open,1.0262f+.246f*open+.3f*wide,1,1-1.07f*wide);
    bool shut = open < .3f;
    card(r,pose,"BN_EYES_LOWLIDS",shut ? .0517f : -.0967f,shut ? .3107f : .3445f,.2114f,.9f,.9f);
    card(r,pose,"BN_EYES_PUPILS",shut ? -.12f : .0382f,.4388f+.07f*s.glance,.6496f,1-.48f*wide,1-.48f*wide);
    if (s.brow) {
        // Hold the end over the near eye, and the other rises above the far one.
        RigMatrix *lids = &pose[rig_joint(r,"BN_EYES_UPLIDS")];
        float x = lids->m[0][3]+.62f*lids->m[0][1]-.2f*lids->m[0][2];
        float y = lids->m[1][3]+.62f*lids->m[1][1]-.2f*lids->m[1][2];
        turn(lids,x,y,s.brow*PI_F/180,0,0);
    }
    bool blowing = s.reed > .5f && !s.away, grin = s.smile > .5f && !blowing, gape = s.gape > .3f && !blowing;
    bool plain = !blowing && !grin && !gape;
    card(r,pose,"BN_MOUTH_FROWN",plain ? .0296f : -.3f,.1636f,.1098f,plain ? 1 : .05f,plain ? 1 : .05f);
    // The puffed cheeks were drawn 330 times too large; the take shrinks them.
    // It leaves them level with the neck. Bring them just in front of it.
    float puff = blowing ? .0031f*s.cheeks : 0;
    card(r,pose,"BN_MOUTH_BLOW",.056f,.1636f,.1098f,puff,puff);
    RigMatrix *cheeks = &pose[rig_joint(r,"BN_MOUTH_BLOW")];
    for (int j = 0; j < 3; ++j) cheeks->m[j][0] *= puff;
    if (gape) {
        // His laugh upside down: aghast. It hangs from the skull into the scarf
        // and brings its own piece of neck.
        card(r,pose,"BN_MOUTH_HAPPY",-.10f,.141f,.05f,.8f,-.6f-.2f*s.gape);
        RigMatrix *neck = &pose[rig_joint(r,"BN_NECK")];
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k) neck->m[j][k] = 0;
    } else card(r,pose,"BN_MOUTH_HAPPY",grin ? .04f : -.5f,.141f,-.12f,grin ? 1 : .05f,grin ? .68f : .05f);
}

bool duel_rig(const RigData *r, DuelSide side)
{
    static const char *const needed[] = {
        "BN_HIP","BN_BODY","BN_NECK","BN_HEAD","BN_SHOULDER_L","BN_SHOULDER_R","BN_ELBOW_L","BN_ELBOW_R","BN_WRIST_L",
        "BN_WRIST_R","BN_FINGER_L","BN_FINGER_R","BN_THIGH_L","BN_THIGH_R","BN_KNEE_L","BN_KNEE_R","BN_FOOT_L",
        "BN_FOOT_R","BN_TOE_L","BN_TOE_R","BN_EYES_UPLIDS","BN_EYES_LOWLIDS","BN_EYES_PUPILS","BN_MOUTH_FROWN",
        "BN_MOUTH_HAPPY","BN_MOUTH_BLOW","BN_HAND_CLARINET"
    };
    for (size_t i = 0; i < sizeof needed/sizeof *needed; ++i)
        if (rig_joint(r,needed[i]) < 0) return false;
    return r->clips[takes[side].play].count == 40 && r->clips[takes[side].bow].count == 60;
}

void duel_pose(const DuelPlan *plan, DuelSide side, float frame, const RigData *r, const RigMatrix *rest,
               RigMatrix *pose)
{
    Stance s = stance(plan,side,frame);
    RigMatrix hold[48];
    rig_sample(r,takes[side].bow,s.bow,hold);
    rig_sample(r,takes[side].play,s.play,pose);
    int hip = rig_joint(r,"BN_HIP"), head = rig_joint(r,"BN_HEAD"), reed = rig_joint(r,"BN_HAND_CLARINET");
    float sx = hold[hip].m[0][3]-pose[hip].m[0][3], sy = hold[hip].m[1][3]-pose[hip].m[1][3];
    for (int i = 0; i < r->bones; ++i) {
        bool feet = leg(r->names[i]);
        if (!feet) {
            pose[i].m[0][3] += sx;
            pose[i].m[1][3] += sy;
        }
        float t = feet ? 0 : s.reed;
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 4; ++x)
                pose[i].m[y][x] = mix(hold[i].m[y][x],pose[i].m[y][x],t);
        // The town draws its own notes.
        if (strstr(r->names[i],"HAND_NOTE")) pose[i] = (RigMatrix){0};
    }
    if (s.away > 0) {
        // The clarinet appears in his hand and disappears there.
        RigMatrix idle[48];
        if (!rest) rig_sample(r,0,0,idle);
        for (int i = 0; i < r->bones; ++i) {
            if (i == reed || strstr(r->names[i],"HAND_NOTE") || strstr(r->names[i],"MIRROR")) continue;
            const RigMatrix *to = rest ? &rest[i] : &idle[i];
            for (int y = 0; y < 3; ++y)
                for (int x = 0; x < 4; ++x) pose[i].m[y][x] = mix(pose[i].m[y][x],to->m[y][x],s.away);
        }
    }
    if (s.limp > 0) {
        hang(r,pose,true,-1.72f,-1.62f,s.limp);
        hang(r,pose,false,-1.66f,-1.50f,s.limp);
    }
    const float degree = PI_F/180*(1-s.away);
    float hx = pose[hip].m[0][3], hy = pose[hip].m[1][3], dx = -.35f*s.dip*(1-s.away), dy = (s.hop-s.dip)*(1-s.away);
    bend_leg(r,pose,false,dx,dy,s.hop,s.tap*degree,0);
    bend_leg(r,pose,true,dx,dy,s.hop,0,s.kick*degree);
    for (int i = 0; i < r->bones; ++i) {
        if (leg(r->names[i])) continue;
        turn(&pose[i],hx,hy,i == hip ? .4f*s.lean*degree : s.lean*degree,dx,dy);
    }
    // The reed stays between his lips, so the head only turns while he isn't playing.
    turn(&pose[head],pose[head].m[0][3],pose[head].m[1][3],s.chin*(1-s.reed)*degree,0,0);
    if (s.away < .5f) face(r,pose,s); // Until then he wears whatever his mood is.
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 3; ++x) pose[reed].m[y][x] *= s.size;
    float whole = s.turn-floorf(s.turn);
    if (whole > 0) {
        // Paper dolls have no back: they flip over their edge.
        float c = cosf(2*PI_F*whole);
        c = copysignf(fmaxf(.12f,fabsf(c)),c);
        for (int i = 0; i < r->bones; ++i) {
            for (int x = 0; x < 3; ++x) pose[i].m[0][x] *= c;
            pose[i].m[0][3] = hx+c*(pose[i].m[0][3]-hx);
        }
    }
}

bool duel_bell(const RigData *r, const RigMatrix *pose, float *x, float *y)
{
    int reed = rig_joint(r,"BN_HAND_CLARINET"), n = 0;
    float sx = 0, sy = 0;
    if (reed < 0) return false;
    for (int i = 0; i < r->vertices; ++i) {
        const RigVertex *v = &r->points[i];
        if (v->joints[0] != reed || v->uv[0] > .05f) continue; // The left end of the drawing.
        for (int k = 0; k < 4; ++k) {
            sx += pose[reed].m[0][k]*v->local[0][k];
            sy += pose[reed].m[1][k]*v->local[0][k];
        }
        ++n;
    }
    if (!n) return false;
    *x = sx/n;
    *y = sy/n;
    return true;
}

void duel_hold(Duel *d)
{
    if (!d->plan) return;
    if (d->halt != d->tick) {
        d->gone = d->halt;
        d->halt = d->tick;
        d->rest = 0;
    }
    if (d->rest < DUEL_FADE) ++d->rest;
}

float duel_note_age(const Duel *d, float born, float frame, float waited)
{
    return frame-born+(born < d->halt ? d->rest+waited : 0);
}

float duel_note_left(const Duel *d, float born, float waited)
{
    if (born < d->gone) return 0;
    if (born >= d->halt) return 1;
    float u = fmaxf(0,fminf(1,(d->rest+waited-10)/(DUEL_FADE-10)));
    return 1-u*u*(3-2*u);
}
