/* HEX-93: movement, choosing somebody and the zap. Nothing in here draws. */
#include "king_jelly_flight.h"

#include "core/boardwalk.h"
#include "core/branches.h"
#include "core/housing.h"
#include "render/homes.h"

#include <math.h>

enum {
    HEIGHT = 186,      // Of his lip while he roams. The roofs are 170 to 200 high.
    BESIDE = 92,       // How far to the side of them he hovers,
    RISE = 46,         // and how much he climbs, so that they stay in full view.
    REACH = 9,         // Cells. He only goes for people nearby.
    PATIENCE = 14*SIM_HZ
};

static float smooth(float t)
{
    t = fminf(1,fmaxf(0,t));
    return t*t*(3-2*t);
}

// A third of the time to squeeze, the rest to open again.
float king_squeeze(float phase)
{
    float u = phase/(2*PI);
    u -= floorf(u);
    return u < .33f ? smooth(u/.33f) : 1-smooth((u-.33f)/.67f);
}

static float roll(KingFlight *k, float low, float high)
{
    unsigned x = k->random;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    k->random = x;
    return low+(high-low)*((x >> 8)/16777216.f);
}

// Move a point on the ground by street pixels.
static Vector2 shift(Vector2 at, float dx, float dy)
{
    return (Vector2){at.x+dx/64+dy/32,at.y+dy/32-dx/64};
}

/* ---- whom ---------------------------------------------------------------- */

// Behind a building nobody would see it. walk_obscured knows the Story lots,
// the cells in front know the houses and shops of a larger town and the crates
// on the boardwalk, which are lower. The ghost ship (HEX-94) asks the same way.
static bool in_the_open(const Game *g, Vector2 p)
{
    if (walk_obscured(&g->town,project(p.x,p.y))) return false;
    int x = (int)roundf(p.x), y = (int)roundf(p.y);
    for (int i = 0; g->city && i <= 3; ++i)
        for (int j = i ? i-1 : 0; j <= 3 && j <= i+1; ++j) {
            Cell c = {x+i,y+j};
            CityId id = city_at(g->city,c);
            if (id && (city_address(g->city,id) || city_location(g->city,id))) return false;
            if (i+j <= 2 && city_ground(g->city,c) == GROUND_PLANKS && city_obstacle(g->city,c)) return false;
        }
    return true;
}

// The people a street moment may stop (free_to_act in encounters.c).
static bool strolling(const Game *g, int who)
{
    const Walker *w = &g->walkers[who];
    return resident_available(g,who) && w->phase == STROLL && !w->offsite && !w->at_work &&
           !w->lifting && !w->arriving && !w->approach && g->lagoon_walker != who+1 &&
           !day_working(&g->day,who) && g->day.work[who].phase == WORK_IDLE &&
           day_trip(&g->day,who) < 0 && !reacting(g,who) && !(g->focus_left > 0 && g->focus_who == who);
}

static bool fish_strolling(const CityHome *h)
{
    return h && !h->construction && h->phase == HOUSE_STROLL && !h->wish.eating;
}

static float distance(Vector2 a, Vector2 b) { return hypotf(a.x-b.x,a.y-b.y); }

// Everybody outside and nearby has the same chance, small fish included.
static bool choose(KingFlight *k, const Game *g)
{
    int found = 0;
    k->who = k->home = -1;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        Vector2 p = g->walkers[i].position;
        if (!strolling(g,i) || encounter_holds(g,i) || distance(p,k->at) > REACH || !in_the_open(g,p)) continue;
        if (roll(k,0,++found) < 1) k->who = i;
    }
    for (size_t i = 0; g->city && i < city_home_count(g->city); ++i) {
        const CityHome *h = city_home(g->city,i);
        Vector2 p = civilian_position(h);
        if (!fish_strolling(h) || distance(p,k->at) > REACH || !in_the_open(g,p)) continue;
        if (roll(k,0,++found) < 1) {
            k->who = -1;
            k->home = (int)i;
        }
    }
    return found > 0;
}

bool king_target(const KingFlight *k, const Game *g, Vector2 *at)
{
    if (k->who >= 0) *at = g->walkers[k->who].position;
    else if (k->home >= 0 && city_home(g->city,k->home)) *at = civilian_position(city_home(g->city,k->home));
    else return false;
    return true;
}

bool king_holds(const KingFlight *k, int who, int home)
{
    return (k->state >= KING_WINDUP || k->struck >= 0) &&
           ((who >= 0 && who == k->who) || (home >= 0 && home == k->home));
}

/* ---- movement ------------------------------------------------------------ */

static void beat(KingFlight *k, float rate)
{
    k->phase += rate/SIM_HZ;
    if (k->phase >= 2*PI) k->phase -= 2*PI;
}

// He pushes himself along with every squeeze and coasts while his bell opens.
static void swim(KingFlight *k, float pace)
{
    Vector2 d = {k->goal.x-k->at.x,k->goal.y-k->at.y};
    float far = fmaxf(.001f,hypotf(d.x,d.y));
    float push = pace*fminf(1,far/2.2f)*(.45f+1.45f*king_squeeze(k->phase))/far;
    k->speed.x += (d.x*push-k->speed.x)*(2.6f/SIM_HZ);
    k->speed.y += (d.y*push-k->speed.y)*(2.6f/SIM_HZ);
    k->at.x += k->speed.x/SIM_HZ;
    k->at.y += k->speed.y/SIM_HZ;
}

// The last bit, without a push: he slows down and comes to rest above the goal.
static void glide(KingFlight *k)
{
    k->speed.x += ((k->goal.x-k->at.x)*2.6f-k->speed.x)*(6.f/SIM_HZ);
    k->speed.y += ((k->goal.y-k->at.y)*2.6f-k->speed.y)*(6.f/SIM_HZ);
    k->at.x += k->speed.x/SIM_HZ;
    k->at.y += k->speed.y/SIM_HZ;
}

static void settle(float *value, float goal, float rate) { *value += (goal-*value)*rate; }

static void wander(KingFlight *k, const Game *g)
{
    for (int i = 0; i < 8; ++i) {
        Vector2 p = {k->at.x+roll(k,-13,13),k->at.y+roll(k,-13,13)};
        if (distance(p,k->at) > 6 && town_land(g,(Cell){(int)roundf(p.x),(int)roundf(p.y)})) {
            k->goal = p;
            return;
        }
    }
    k->goal = (Vector2){TOWN_SIZE*.5f,TOWN_SIZE*.5f};
}

// On to the far side, and behind them, so that nothing hangs in front of the show.
static void drift_on(KingFlight *k, const Game *g)
{
    for (int far = 700; far >= 300; far -= 100) {
        k->goal = shift(k->at,-k->side*far,-far*.21f);
        if (town_land(g,(Cell){(int)roundf(k->goal.x),(int)roundf(k->goal.y)})) return;
    }
    wander(k,g);
}

static void enter(KingFlight *k, KingState state)
{
    k->state = state;
    k->ticks = 0;
}

void king_start(KingFlight *k, Vector2 at, Vector2 goal, unsigned seed)
{
    *k = (KingFlight){.at=at,.goal=goal,.height=HEIGHT,.who=-1,.home=-1,.struck=-1,
                      .calm=2*SIM_HZ,.random=seed | 1u,.side=1};
}

// Stay on the side he comes from, so that he never has to cross them.
static void hunt(KingFlight *k, Vector2 them)
{
    k->side = k->at.x-k->at.y >= them.x-them.y ? 1 : -1;
    enter(k,KING_HUNT);
}

void king_send(KingFlight *k, const Game *g, int who, int home)
{
    Vector2 them;
    k->who = who;
    k->home = home;
    if (king_target(k,g,&them)) hunt(k,them);
}

void king_step(KingFlight *k, const Game *g)
{
    Vector2 them = {0};
    float height = HEIGHT;
    ++k->ticks;
    if (k->struck >= 0 && ++k->struck >= ZAPPED_TICKS) {
        k->struck = -1;
        k->who = k->home = -1;
    }
    // Work, a click or a meal comes first. He then has to look for somebody else.
    bool valid = king_target(k,g,&them) && (k->who < 0 ? fish_strolling(city_home(g->city,k->home)) : strolling(g,k->who));
    if ((k->state == KING_HUNT || k->state == KING_WINDUP) && (!valid || k->ticks > PATIENCE)) {
        k->who = k->home = -1;
        k->calm = 3*SIM_HZ;
        enter(k,KING_ROAM);
    }

    switch (k->state) {
    case KING_ROAM:
        beat(k,3.3f);
        swim(k,1.75f);
        if (distance(k->at,k->goal) < 1.2f) wander(k,g);
        if (k->calm > 0) --k->calm;
        else if (k->struck < 0) {
            if (choose(k,g) && king_target(k,g,&them)) hunt(k,them);
            else k->calm = 2*SIM_HZ;
        }
        break;
    case KING_HUNT:
        k->goal = shift(them,k->side*BESIDE,-10);
        beat(k,3.7f);
        swim(k,1.9f);
        // They see him coming and stop. He would never quite catch up with a walker.
        if (distance(k->at,k->goal) < 1.4f) enter(k,KING_WINDUP);
        break;
    case KING_WINDUP:
        k->goal = shift(them,k->side*BESIDE,-10);
        beat(k,1.1f);
        glide(k);
        height += RISE*smooth(k->ticks/26.f);
        if (k->ticks >= WINDUP_TICKS) {
            k->struck = 0;
            k->phase = 0; // The bolt goes out with a squeeze.
            enter(k,KING_STRIKE);
        }
        break;
    case KING_STRIKE:
        beat(k,5);
        glide(k);
        height += RISE-14;
        if (k->ticks >= BOLT_TICKS) {
            k->calm = (int)roll(k,45*SIM_HZ,90*SIM_HZ);
            drift_on(k,g);
            enter(k,KING_ROAM);
        }
        break;
    }

    // He faces where he swims, and the one he's about to zap.
    float dx = (k->speed.x-k->speed.y)*32;
    bool busy = k->state == KING_WINDUP || k->state == KING_STRIKE;
    settle(&k->turn,busy ? -k->side*50 : fminf(62,fmaxf(-62,dx*1.3f)),busy ? .12f : .055f);
    settle(&k->lean,busy ? k->side*5 : fminf(13,fmaxf(-13,dx*.16f)),.08f);
    settle(&k->height,height,k->state == KING_STRIKE ? .35f : .09f);
}
