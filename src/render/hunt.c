/* The swimmer, its shadow, the hand and the net share one clock. Closing
 * the map only stops drawing it; it never creates another target. */
#include "render/hunt.h"
#include "render/outfit_art.h"

#include <math.h>

static const Vector2 centers[] = {
    {5,7}, {6,15}, {13,5}, {11,14}, {14,9},
    {5,21}, {21,4}, {12,21}, {21,12}, {21,22}
};
_Static_assert(sizeof centers/sizeof *centers == FIELD_SWIMMERS, "One center per swimmer");

static float ease(float a, float b, float t)
{
    float u = fminf(1,fmaxf(0,(t-a)/(b-a)));
    return u*u*(3-2*u);
}

static Vector2 between(Vector2 a, Vector2 b, float u)
{
    return (Vector2){a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u};
}

static float clock_time(const Game *g)
{
    return (g->clock.ticks % (SIM_HZ*3600)+g->clock.remainder)/SIM_HZ;
}

static Vector2 drift(int id, float t)
{
    Vector2 c = centers[id];
    float flow = t*(PI/10)+id*2.4f, wave = t*(PI/5)+id*1.7f;
    float x = .87f*sinf(flow)+.32f*sinf(wave);
    float y = .51f*cosf(flow)+.3f*cosf(wave);
    return (Vector2){c.x+x+y,c.y-x+y};
}

Vector2 field_jelly_spot(const Game *g, int id)
{
    if ((unsigned)id >= FIELD_SWIMMERS) return (Vector2){0};
    return drift(id,clock_time(g));
}

// Keep the tap's short evasive kick even when the player starts immediately.
static FieldJelly swimmer(TownCamera camera, int id, float time, float since_tap)
{
    Vector2 c = drift(id,time);
    float z = zoom_scale(camera.zoom);
    float pulse = time*(4*PI/5)+id*1.7f;
    float u = fminf(1,fmaxf(0,since_tap));
    float kick = 7*u*(1-u)*(1-u), side = id%2 ? 1 : -1;
    Vector2 ground = cell_screen(camera,c.x,c.y);
    Vector2 p = {ground.x+side*44*kick*z,ground.y-(57+id%3*8+9*sinf(pulse)+53*kick)*z};
    return (FieldJelly){ground,p,(29+(id*7)%13)*z,13*cosf(time*(PI/5)+id*1.7f)+side*20*kick,
                        pulse,field_jelly_color(id)};
}

FieldJelly field_swimmer(const Game *g, TownCamera camera, int id)
{
    float tap = g->field_jelly == id+1 ? (g->clock.ticks-g->field_tap+g->clock.remainder)/SIM_HZ : 1;
    return swimmer(camera,id,clock_time(g),tap);
}

static bool chasing(const Game *g, int i)
{
    return g->day.trips[i].fields && g->day.trips[i].ticks > 0;
}

// Prefer the swimmer's own range. Move its flight gradually into open
// space if a building or a second fishing party occupies that range.
static Vector2 clearing(const FirstDay *d, Vector2 preferred, const Vector2 *other)
{
    Vector2 sites[DEST_LIMIT];
    int n = 0;
    for (int i = 0; i < DEST_LIMIT; ++i) {
        Site s = d->sites[MEADOW][i];
        if (!s.kind) continue;
        Footprint size = site_size(s.kind,site_flipped(d,MEADOW,i));
        sites[n++] = project(s.x+(size.w-1)*.5f,s.y+(size.h-1)*.5f);
    }
    Vector2 center = preferred, goal = project(preferred.x,preferred.y);
    float best = INFINITY;
    for (int k = -1; k < MEADOW_SIZE*MEADOW_SIZE; ++k) {
        Vector2 c = k < 0 ? preferred : (Vector2){k%MEADOW_SIZE,k/MEADOW_SIZE};
        if (c.x < 3 || c.y < 3 || c.x > MEADOW_SIZE-4 || c.y > MEADOW_SIZE-4) continue;
        Vector2 p = project(c.x,c.y);
        float dx = p.x-goal.x, dy = p.y-goal.y;
        float score = dx*dx+dy*dy;
        if (score >= best) continue;
        if (other && fabsf(p.x-other->x) < 420 && fabsf(p.y-other->y) < 154) continue;
        for (int j = 0; j < n; ++j) {
            float dy_site = sites[j].y-p.y;
            if (fabsf(p.x-sites[j].x) < 246 && dy_site > -80 && dy_site < 116)
                score += 4000000;
        }
        if (score >= best) continue;
        center = c;
        best = score;
        if (best == 0) break;
    }
    return center;
}

Vector2 fields_clearing(const Game *g, int index)
{
    // Choose once per outing. Editing a nearby patch must not teleport
    // the hunters, even if the player builds directly on their route.
    if (g->field_spot[index].x) return g->field_spot[index];
    int first = g->day.trips[1].ticks < g->day.trips[0].ticks;
    if (g->field_spot[1-index].x) first = 1-index;
    Vector2 reserved = {0};
    for (int j = 0; j < TRIP_COUNT; ++j) {
        int i = (first+j)%TRIP_COUNT;
        if (!chasing(g,i)) continue;
        Vector2 spot = g->field_spot[i];
        if (!spot.x) {
            int target = g->day.field_target[i];
            spot = target ? centers[target-1] : (Vector2){12.5f,12.5f};
            spot = clearing(&g->day,spot,j && chasing(g,first) ? &reserved : NULL);
        }
        if (index == i) return spot;
        reserved = project(spot.x,spot.y);
    }
    return (Vector2){12.5f,12.5f};
}

static int nearest(Vector2 focus, int color, unsigned taken)
{
    int best_id = -1;
    float best = INFINITY;
    for (int i = 0; i < FIELD_SWIMMERS; ++i) {
        if (taken & (1u<<i)) continue;
        Vector2 p = project(centers[i].x,centers[i].y);
        float dx = p.x-focus.x, dy = p.y-focus.y;
        int palette = field_jelly_color(i);
        float score = dx*dx+dy*dy;
        if (palette != color) score += palette == JELLY_PINK ? 4000000 : 8000000;
        if (score < best) {
            best_id = i;
            best = score;
        }
    }
    return best_id;
}

// An older save knows only the color of its quarry. Account for such
// trips after the explicit IDs, then allocate one swimmer per working trap.
static unsigned population(const Game *g, int ids[TRIP_COUNT])
{
    unsigned taken = 0;
    for (int i = 0; i < FIELD_SWIMMERS; ++i)
        if (g->field_return[i] > g->clock.ticks) taken |= 1u<<i;
    for (int i = 0; i < TRIP_COUNT; ++i) {
        ids[i] = g->day.field_target[i]-1;
        if (chasing(g,i) && ids[i] >= 0) taken |= 1u<<ids[i];
    }
    for (int i = 0; i < TRIP_COUNT; ++i) {
        if (!chasing(g,i) || ids[i] >= 0) continue;
        Vector2 spot = fields_clearing(g,i);
        ids[i] = nearest(project(spot.x,spot.y),g->day.trips[i].color,taken);
        taken |= 1u<<ids[i];
    }
    static const int order[FIELD_SWIMMERS] = {9,6,5,8,7,0,1,2,4,3};
    int traps = 0;
    for (int i = 0; i < DEST_LIMIT; ++i) {
        Site s = g->day.sites[MEADOW][i];
        if (s.kind == SITE_TRAP && s.ticks > 0) ++traps;
    }
    for (int i = 0; traps && i < FIELD_SWIMMERS; ++i) {
        unsigned bit = 1u<<order[i];
        if (taken & bit) continue;
        taken |= bit;
        --traps;
    }
    return taken;
}

unsigned fields_taken(const Game *g)
{
    int ids[TRIP_COUNT];
    return population(g,ids);
}

void fields_restore(Game *g)
{
    // Reserve both clearings before offline catch-up can finish the older
    // trip. The remaining hunter then keeps that position when fishing solo.
    for (int i = 0; i < TRIP_COUNT; ++i)
        if (chasing(g,i)) g->field_spot[i] = fields_clearing(g,i);
}

void fields_end(Game *g, const FirstDay *before)
{
    for (int i = 0; i < TRIP_COUNT; ++i) {
        int id = before->field_target[i]-1;
        if (id < 0 || g->day.trips[i].ticks) continue;
        FishingTrip t = before->trips[i];
        if (t.color == JELLY_PINK || t.caught)
            g->field_return[id] = g->clock.ticks+6*SIM_HZ;
        g->field_spot[i] = (Vector2){0};
    }
}

bool fields_start(Game *g, int who, bool pair)
{
    unsigned taken = fields_taken(g);
    int id = g->field_jelly ? g->field_jelly-1 :
             nearest(g->destination.views[MEADOW].center,day_fish_color(&g->day),taken);
    if ((unsigned)id >= FIELD_SWIMMERS || (taken & (1u<<id)) ||
        !day_fields_target(&g->day,who,pair,id)) return false;
    int slot = day_trip(&g->day,who);
    g->field_launch[slot] = g->clock.ticks+1;
    g->field_kick[slot] = g->field_jelly ? g->field_tap+1 : 0;
    g->field_return[id] = 0;
    g->field_spot[slot] = (Vector2){0};
    g->field_spot[slot] = fields_clearing(g,slot);
    return true;
}

// Chase and feints run on live ticks at both speeds. The final sweep is
// timed backwards from completion. Once committed, don't rewind a catch
// if the player switches back to 1x during the swing.
void fields_speed_change(Game *g)
{
    if (!g->fast) return;
    for (int i = 0; i < TRIP_COUNT; ++i) {
        int left = (g->day.trips[i].ticks+19)/20;
        if (g->day.field_target[i] && left <= 3*SIM_HZ && !g->day.field_finish[i])
            g->day.field_finish[i] = left+1;
    }
}

static float time_left(const Game *g, int slot)
{
    float ticks = g->day.trips[slot].ticks/(g->fast ? 20.f : 1.f);
    if (g->day.field_finish[slot]) ticks = fminf(ticks,g->day.field_finish[slot]-1);
    return fmaxf(0,(ticks-g->clock.remainder)/SIM_HZ);
}

static float elapsed(const Game *g, int slot)
{
    unsigned long long launch = g->field_launch[slot];
    // Reloaded hunters resume pursuit in their saved swimmer's clearing.
    return launch ? (g->clock.ticks+1-launch+g->clock.remainder)/SIM_HZ :
                    (g->clock.ticks+g->clock.remainder)/SIM_HZ+4;
}

enum { NET_LENGTH = 66 };
static const float finish = 2.15f;

HuntingPose hunting_pose(const Game *g, int slot, int who)
{
    float age = elapsed(g,slot);
    float left = time_left(g,slot);
    bool lead = who == (slot ? PATRICK : SPONGEBOB);
    float sweep = finish-left;
    // Alternate attempts instead of crossing two nets through one bell.
    float beat = fmodf(age+(lead ? 0 : 2.85f),5.7f)-2.15f;
    float feint = (1-ease(-2.2f,-1.15f,sweep))*ease(.15f,.85f,age);
    float t = lead && sweep > -1.15f ? sweep : beat;
    float weight = lead && sweep > -1.15f ? 1 : feint;
    float wind = ease(-.9f,-.35f,t)*(1-ease(-.35f,-.04f,t));
    float strike = ease(-.34f,.03f,t)*(1-ease(.16f,.74f,t));
    float land = ease(.2f,.37f,t)*(1-ease(.37f,.59f,t));
    return (HuntingPose){age,wind*weight,strike*weight,land*weight,
                         ease(lead ? .28f : -.55f,.86f,sweep)};
}

// A continuous flight, sampled again a fraction of a second earlier for
// each hunter. A following resident is never rigidly attached to the bell.
static FieldJelly flight(const Game *g, TownCamera camera, int slot, int id,
                         Vector2 clear, float lag)
{
    float age = elapsed(g,slot)-lag;
    float time = clock_time(g)-lag;
    unsigned long long kick = g->field_kick[slot];
    float tap = kick ? (g->clock.ticks+1-kick+g->clock.remainder)/SIM_HZ-lag : 1;
    FieldJelly jelly = swimmer(camera,id,time,tap);
    jelly.color = g->day.trips[slot].color;
    float z = zoom_scale(camera.zoom);
    float start = ease(0,2.4f,age);
    Vector2 shift = project(clear.x-centers[id].x,clear.y-centers[id].y);
    float weave = 34*sinf(age*1.57f+id)+13*sinf(age*2.63f);
    float up = 12*sinf(age*2.2f+id);
    // The target ducks past the practice swings, then levels out for the
    // last approach. Never replace it with an extra chase sprite.
    float beat = fmodf(age+5.7f,5.7f);
    float dodge = ease(1.63f,2.13f,beat)*(1-ease(2.15f,2.81f,beat));
    if (g->day.trips[slot].members == ((1<<SPONGEBOB)|(1<<PATRICK)))
        dodge += ease(4.5f,5,beat)*(1-ease(5,5.6f,beat));
    dodge *= ease(2.9f,4.2f,time_left(g,slot)+lag);
    float dx = start*(shift.x+weave)*z, dy = start*(shift.y+up)*z;
    jelly.ground.x += dx;
    jelly.ground.y += dy;
    jelly.bell.x += dx;
    jelly.bell.y += dy-(start*14+dodge*42)*z;
    return jelly;
}

static Hunter hunter(const Game *g, const Art *art, TownCamera camera, int slot, int id,
                     Vector2 clear, FieldJelly target, int who, float sweep)
{
    HuntingPose pose = hunting_pose(g,slot,who);
    bool pat = who == PATRICK, lead = who == (slot ? PATRICK : SPONGEBOB);
    float z = zoom_scale(camera.zoom), side = pat ? -1 : 1;
    float lag = pat ? .52f : .38f;
    FieldJelly trail = flight(g,camera,slot,id,clear,lag+fmaxf(0,sweep-lag*.6f));
    float approach = ease(-1.15f,-.22f,sweep);
    float run = 1-ease(0,1.8f,pose.age);
    float rhythm = sinf(pose.age*(pat ? 5 : 6)+slot*2);
    float reach = 128+8*rhythm+78*run+12*pose.windup-23*pose.strike;
    float gap = lead ? 108 : 164;
    float x = trail.ground.x-side*reach*z;
    float y = trail.ground.y+(10+rhythm*4)*z;
    x += (target.bell.x-side*gap*z-x)*approach;
    y += (target.ground.y+12*z-y)*approach;
    // Both exported idle clips hold their soles above the rig origin.
    float leap = pose.strike*(pat ? 14 : 19)-pose.rest*(pat ? 9 : 3);
    float height = (pat ? 87 : 81)*z, width = height*(pat ? .83f : .79f);
    Rectangle box = {x-width/2,y-height-leap*z,width,height};
    Vector2 grip = art && art->cast ? actor_anchor(art,who,box,pat) :
                   (Vector2){x+41*side*z,box.y+height*.3f};
    float tilt = (43+6*rhythm+38*pose.windup-48*pose.strike)*(1-pose.rest)+(lead ? 25 : 52)*pose.rest;
    float turn = .6f+.22f*rhythm;
    if (lead && sweep > -.35f) {
        // Set the feet to put the bell exactly one shaft length away, then
        // rotate through contact and turn the open hoop into a hanging bag.
        float aim = ease(-.35f,0,sweep)*(1-ease(0,.68f,sweep));
        float length = NET_LENGTH*z;
        float dy = fmaxf(-.8f,fminf(.8f,(grip.y-target.bell.y)/length));
        float adjust = target.bell.x-side*length*sqrtf(1-dy*dy)-grip.x;
        box.x += adjust*aim;
        grip.x += adjust*aim;
        x += adjust*aim;
        tilt += (asinf(dy)*RAD2DEG-24*sinf(6*sweep)-tilt)*aim;
        turn = .73f-1.73f*ease(-.22f,.33f,sweep);
    }
    Vector2 rim = {grip.x+side*NET_LENGTH*z*cosf(tilt*DEG2RAD),
                   grip.y-NET_LENGTH*z*sinf(tilt*DEG2RAD)};
    HandColors hand = art ? resident_dress(art,g,who).hand : (HandColors){0};
    return (Hunter){box,resident_shape_facing(g,who,box,pat),{x,y},{grip,rim,z,turn,who,hand},pat};
}

FieldHunt field_hunt(const Game *g, const Art *art, TownCamera camera, int slot)
{
    int ids[TRIP_COUNT];
    population(g,ids);
    int id = ids[slot], leader = slot ? PATRICK : SPONGEBOB;
    FishingTrip trip = g->day.trips[slot];
    Vector2 clear = fields_clearing(g,slot);
    float sweep = finish-time_left(g,slot);
    FieldHunt h = {.pair=trip.members != (1<<leader),.caught=trip.color == JELLY_PINK || trip.caught,
                   .contact=sweep};
    h.target = flight(g,camera,slot,id,clear,fmaxf(0,sweep));
    h.leader = hunter(g,art,camera,slot,id,clear,h.target,leader,sweep);
    if (h.pair) h.partner = hunter(g,art,camera,slot,id,clear,h.target,
                                    slot ? SPONGEBOB : PATRICK,sweep);
    if (sweep > 0) {
        float z = zoom_scale(camera.zoom);
        h.inside = ease(0,.29f,sweep);
        h.release = h.caught ? 0 : ease(.52f,finish,sweep);
        Vector2 pocket = net_pocket(h.leader.net);
        Vector2 net = between(h.leader.net.rim,pocket,h.inside);
        float side = h.leader.left ? -1 : 1;
        FieldJelly wild = field_swimmer(g,camera,id);
        h.target.bell = between(net,wild.bell,h.release);
        float arc = sinf(PI*h.release)*z;
        h.target.bell.x += side*51*arc;
        h.target.bell.y -= 112*arc;
        h.target.ground = between(h.target.ground,wild.ground,h.release);
        h.target.width += (24*z-h.target.width)*h.inside*(1-h.release);
        h.target.pulse += (wild.pulse-h.target.pulse)*h.release + sweep*3*(1-h.release);
        h.target.tilt += (side*14*sinf(8*sweep)-h.target.tilt)*h.inside;
        h.target.tilt += (wild.tilt-h.target.tilt)*h.release;
    }
    return h;
}
