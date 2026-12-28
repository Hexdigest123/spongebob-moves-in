#include "render/flyby.h"

#include "core/boardwalk.h"
#include "core/branches.h"
#include "core/housing.h"
#include "core/drops.h"
#include "core/level.h"

#include <math.h>

enum {
    EASING = 45,      // Ticks to brake or to pick up speed.
    REACH = 9,        // Cells the captain goes for somebody.
    ALTITUDE = 140,   // Of the keel, above the ground.
    DECK_X = 52, DECK = 42, // The foredeck, from the middle of the keel.
    BESIDE = 78,      // The captain's distance from them, on screen.
    HOVER = 7
};
// Cells per tick. Lower right is +x and lower left +y, so one picture and its
// mirror image are all the views a course needs.
static const float cruise = .105f, drift = .014f;
// From them to the ground below the ship at FLYBY_BOO, along and across the course.
// High enough on screen that a looming captain still fits below the keel.
static const float behind = 5.1f, across = -.4f;

static float ramp(float t, float from, float to)
{
    float u = fminf(1,fmaxf(0,(t-from)/(to-from)));
    return u*u*(3-2*u);
}

static float accent(float t, float center, float radius)
{
    float u = fmaxf(0,1-fabsf(t-center)/radius);
    return u*u*(3-2*u);
}

static float mix(float a, float b, float t) { return a+(b-a)*t; }

// Move a point on the ground by street pixels.
static Vector2 shift(Vector2 at, float dx, float dy)
{
    return (Vector2){at.x+dx/64+dy/32,at.y+dy/32-dx/64};
}

/* ---- the visit ------------------------------------------------------------ */

// Where they'll be in a while, if nothing stops them.
static Vector2 later(const Walker *w, int ticks)
{
    int hops = (ticks+w->elapsed-w->rest)/(w->duration > 0 ? w->duration : 20);
    if (hops <= 0 || w->remaining <= 0) return w->position;
    Cell c = w->route[w->remaining > hops ? w->remaining-hops : 0];
    return (Vector2){c.x,c.y};
}

// Behind a building nobody would see it. walk_obscured knows the Story lots,
// the cells in front know the houses and shops of a larger town and the crates
// on the boardwalk, which are lower.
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

// Separate continuing a visit from inviting someone to a new one.
static bool strolling(const Game *g, int who)
{
    if ((unsigned)who >= RESIDENT_COUNT || g->mode != STORY) return false;
    const FirstDay *d = &g->day;
    const Walker *w = &g->walkers[who];
    return resident_available(g,who) && w->phase == STROLL && !w->offsite && !w->at_work &&
           (unsigned)w->remaining <= TOWN_SIZE*TOWN_SIZE &&
           !w->lifting && !w->arriving && !w->approach && g->lagoon_walker != who+1 &&
           !w->teleport && !w->lagoon_guest && !w->build_site && !w->passing && !w->sign_route &&
           !w->spar_reserved && !w->outing_wait &&
           !d->visits[who] && !day_working(d,who) && day_job(d,who).phase == WORK_IDLE &&
           day_trip(d,who) < 0 && !reacting(g,who) && !(g->focus_left > 0 && g->focus_who == who) &&
           !encounter_holds(g,who) && !(d->school.members & (1<<who)) &&
           !(d->outing.kind && (OUTING_PAIR & (1<<who))) &&
           !(who < MOMENT_BONUS_SHIFT && (d->moments & (1<<who))) &&
           !(who == SPONGEBOB && (d->leash.kind || d->work[SANDY].phase == WORK_SPAR_READY)) &&
           !(who == PLANKTON && d->lab_ticks) && !(who == KRABS && g->coin.left) &&
           !(who == SQUIDWARD && (g->clarinet_left || g->encounters.retreat)) &&
           !(who == SQUILLIAM && w->rest && !w->groomed) &&
           !(d->beach.kind && (who == LARRY || (who == SANDY && d->beach.kind == CONTEST))) &&
           !(g->police_grin && (is_officer(who) || who == PATRICK)) &&
           !(who == GENE && d->critic.phase) && bot_performance_frame(g,who) < 0;
}

bool street_stroller(const Game *g, int who)
{
    return strolling(g,who) && !g->startled[who] && !(g->flyby.ticks && g->flyby.who == who);
}

// Out for a stroll, and in the open by the time he gets to them.
static bool eligible(const Game *g, int who, int ticks)
{
    return street_stroller(g,who) && in_the_open(g,later(&g->walkers[who],ticks));
}

void flyby_send(Flyby *f, const Game *g, int who, bool left)
{
    Vector2 p = later(&g->walkers[who],FLYBY_HUSH);
    p.x += left ? across : -behind;
    p.y += left ? -behind : across;
    *f = (Flyby){.ticks=1,.left=left,.who=who,.meet=p,.id=1};
}

// Include civilian addresses and branches, but never the edges of empty parcels.
static Vector2 center(const Game *g)
{
    double x = 0, y = 0;
    int n = g->town.count;
    for (int i = 0; i < g->town.count; ++i) {
        Object o = g->town.objects[i];
        Footprint size = town_footprint(&g->town,footprints,i);
        x += o.x+.5*(size.w-1);
        y += o.y+.5*(size.h-1);
    }
    for (size_t i = 0; i < city_home_count(g->city); ++i) {
        Cell p = city_home(g->city,i)->at;
        x += p.x+.5;
        y += p.y+.5;
        ++n;
    }
    for (size_t i = 0; i < city_branch_count(g->city); ++i) {
        Cell p = city_branch(g->city,i)->at;
        x += p.x;
        y += p.y;
        ++n;
    }
    return n ? (Vector2){x/n,y/n} : (Vector2){0};
}

bool flyby_start(Flyby *f, const Game *g, unsigned seed)
{
    if (f->ticks || drop_count(&g->day) >= DROP_LIMIT) return false;
    Vector2 town = center(g);
    float best = INFINITY;
    int target = -1;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        int who = (i+seed/2)%RESIDENT_COUNT;
        if (!eligible(g,who,FLYBY_HUSH)) continue;
        Vector2 p = later(&g->walkers[who],FLYBY_HUSH);
        float distance = hypotf(p.x-town.x,p.y-town.y);
        if (distance < best) {
            target = who;
            best = distance;
        }
    }
    if (target < 0) return false;
    flyby_send(f,g,target,seed & 1);
    f->seed = seed;
    return true;
}

void flyby_cancel(Flyby *f)
{
    if (!f->ticks || f->who < 0) return;
    if (!f->drop && f->act) f->returning = f->ticks;
    f->who = -1;
    f->step = (Vector2){0};
}

static uint32_t mix_seed(uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    return value ^ (value >> 16);
}

void flyby_step(Flyby *f, Game *g)
{
    if (!f->ticks) return;
    if (++f->ticks > FLYBY_TICKS) {
        *f = (Flyby){.who=-1};
        return;
    }
    // Keep the original target. A visitor never switches to a bystander.
    if (f->who < 0) return;
    if (f->ticks >= FLYBY_RELEASE || !strolling(g,f->who)) {
        flyby_cancel(f);
        return;
    }
    if (f->ticks == FLYBY_LOOK) {
        Vector2 goal = {f->meet.x-(f->left ? across : -behind),f->meet.y-(f->left ? -behind : across)};
        Vector2 p = later(&g->walkers[f->who],FLYBY_HUSH-FLYBY_LOOK);
        if (hypotf(p.x-goal.x,p.y-goal.y) >= REACH || !in_the_open(g,p)) {
            flyby_cancel(f);
            return;
        }
        f->act = true;
        f->spot = g->walkers[f->who].position;
    }
    f->step = (Vector2){0};
    if (f->act && f->who >= 0) {
        Vector2 p = g->walkers[f->who].position;
        f->step = (Vector2){p.x-f->spot.x,p.y-f->spot.y};
        f->spot = p;
        if (f->ticks >= FLYBY_HUSH && !f->drop && !in_the_open(g,p)) {
            flyby_cancel(f);
            return;
        }
        if (f->ticks == FLYBY_BOO) {
            Cell at = {(int)roundf(p.x)+(int)!f->left,(int)roundf(p.y)+(int)f->left};
            if (!drop_offer(&g->day,&g->town,g->city,at,f->id,mix_seed(f->seed ^ 0xb48de59bu))) {
                flyby_cancel(f);
                return;
            }
            f->drop = f->id;
            g->startled[f->who] = 3*60*SIM_HZ;
            g->dirty = true;
        }
    }
}

static int visit_id(int64_t now)
{
    return 1+(uint32_t)(now/SKY_TICKS)%0x3fffffffu;
}

static int64_t flyby_saved_start(const FirstDay *day)
{
    // Pre-SHIP saves can prove a visit only through a matching waiting
    // reward. The save time is a conservative bound on that start.
    if (day->ship_start) return day->ship_start;
    int64_t saved = day->saved_at;
    if (saved > 0 && saved%SKY_TICKS >= DAYLIGHT_TICKS &&
        drop_slot(day,visit_id(saved)) >= 0) return saved;
    return 0;
}

void flyby_remember(Game *g, int slot, const FirstDay *day)
{
    int64_t start = flyby_saved_start(day);
    if (!start) return;
    ShipVisit *v = &g->ship_history.slots[slot];
    // Re-reading the same file must not revive a pre-reboot timestamp or
    // restart a replacement wait observed while another town was open.
    if (v->start != start || v->saved_ms != day->ship_ms)
        *v = (ShipVisit){start,day->ship_ms,day->ship_ms};
    if (start > g->last_ship) g->last_ship = start;
    if (v->anchor_ms > g->last_ship_ms) g->last_ship_ms = v->anchor_ms;
}

void flyby_resume(Game *g)
{
    // Preserve this town's evidence even if the player collects immediately.
    g->day.ship_start = flyby_saved_start(&g->day);
    flyby_remember(g,g->town_slot,&g->day);
}

static void resume_wait(Game *g)
{
    int64_t now = g->uptime_ms;
    if (!g->last_ship || now <= 0) return;
    // UTC may have gone backwards between independent visits. Keep every
    // usable start on the continuing clock, even one from an earlier night.
    ShipHistory *history = &g->ship_history;
    int64_t recent = history->confirmed_ms;
    if (recent > now) recent = now;
    bool latest_seen = false, latest_known = false;
    for (int i = 0; i < SAVE_COUNT; ++i) {
        ShipVisit *v = &history->slots[i];
        if (v->anchor_ms > now)
            v->anchor_ms = v->anchor_ms == history->confirmed_ms ? now : 0;
        if (v->anchor_ms > recent) recent = v->anchor_ms;
        if (v->start == g->last_ship) {
            latest_seen = true;
            if (v->anchor_ms) latest_known = true;
        }
    }
    // With no usable sample for the latest UTC visit, measure a full
    // interval from here. Only its owner can persist the replacement.
    if (!recent || (latest_seen && !latest_known)) {
        recent = now;
        for (int i = 0; i < SAVE_COUNT; ++i)
            if (history->slots[i].start == g->last_ship)
                history->slots[i].anchor_ms = now;
    }
    history->confirmed_ms = g->last_ship_ms = recent;
    ShipVisit *own = &history->slots[g->town_slot];
    if (own->start == g->day.ship_start && own->anchor_ms && own->anchor_ms != g->day.ship_ms) {
        g->day.ship_ms = own->anchor_ms;
        g->dirty = true;
    }
}

void flyby_tick(Game *g)
{
    if (g->mode != STORY) return;
    resume_wait(g);
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (g->startled[i]) --g->startled[i];
    Flyby *f = &g->flyby;
    int64_t now = g->day.saved_at;
    bool night = g->sky_ticks >= DAYLIGHT_TICKS && g->sky_ticks < SKY_TICKS;
    bool browsing = g->panel == NO_PANEL && g->tool == BROWSE && !g->pending_talk &&
                    !g->arrivals && !g->replay && !g->activity_open && !cake_airborne(g);
    if (f->ticks) {
        if (!night || !browsing || now < g->last_ship || now/SKY_TICKS != g->last_ship/SKY_TICKS)
            flyby_cancel(f);
        flyby_step(f,g);
        return;
    }
    if (!night || !browsing || now <= 0 || g->sky_ticks > SKY_TICKS-FLYBY_TICKS ||
        (g->last_ship && (now/SKY_TICKS <= g->last_ship/SKY_TICKS ||
                          g->uptime_ms-g->last_ship_ms < 480000)) ||
        g->drag_food >= 0 || (g->pressed && !g->panning) || drop_count(&g->day) == DROP_LIMIT) return;
    if (g->sky_retry > 0) {
        --g->sky_retry;
        return;
    }
    g->sky_retry = SIM_HZ-1;
    if (day_population(&g->day) <= 3) return;
    // A nightly stream independent of the order of searches, meals and jobs.
    uint32_t night_id = (uint32_t)(now/SKY_TICKS);
    uint32_t seed = (uint32_t)city_seed(g->city);
    for (int i = 0; i < NAME_SIZE && g->day.name[i]; ++i)
        seed = (seed^(unsigned char)g->day.name[i])*16777619u;
    if (!flyby_start(f,g,mix_seed(seed ^ night_id))) return;
    f->id = visit_id(now);
    g->day.ship_start = g->last_ship = now;
    g->day.ship_ms = g->last_ship_ms = g->uptime_ms;
    g->ship_history.confirmed_ms = g->uptime_ms;
    g->ship_history.slots[g->town_slot] = (ShipVisit){now,g->uptime_ms,g->uptime_ms};
    g->dirty = true;
}

bool flyby_holds(const Flyby *f, int who)
{
    return who >= 0 && f->act && f->who == who && f->ticks >= FLYBY_HUSH && f->ticks < FLYBY_RELEASE;
}

/* ---- the ship ------------------------------------------------------------- */

// The integral of ramp(t,from,from+EASING), so that the place follows from the
// time alone and no frame rate can add up to a different course.
static float eased(float t, float from)
{
    float u = (t-from)/EASING;
    return EASING*(u <= 0 ? 0 : u >= 1 ? u-.5f : u*u*u*(1-.5f*u));
}

static float covered(float t)
{
    return cruise*t-(cruise-drift)*(eased(t,FLYBY_LOOK)-eased(t,FLYBY_LEAVE+12));
}

Flight flyby_ship(const Flyby *f, float alpha)
{
    Flight s = {.at=f->meet,.left=f->left};
    if (!f->ticks) return s;
    float t = f->ticks-1+alpha, along = covered(t)-covered(FLYBY_BOO);
    if (f->left) s.at.y += along;
    else s.at.x += along;
    s.path = covered(t);
    s.height = ALTITUDE+5*sinf(t*2*PI/106);
    // The bow dips as it brakes and lifts as it pulls away.
    s.tilt = 1.4f*sinf(t*2*PI/171)+2.2f*accent(t,FLYBY_LOOK+20,34)-2.6f*accent(t,FLYBY_LEAVE+32,36);
    s.fade = fminf(ramp(t,0,48),1-ramp(t,FLYBY_TICKS-48,FLYBY_TICKS));
    return s;
}

/* ---- the captain ---------------------------------------------------------- */

Captain flyby_captain(const Flyby *f, float alpha)
{
    Captain c = {.flight={.left=f->left},.size=1,.stretch=1};
    float t = f->ticks-1+alpha;
    if (!f->act || t < FLYBY_LOOK || t > FLYBY_ABOARD+14) return c;

    float side = f->left ? -1 : 1;
    Flight ship = flyby_ship(f,alpha);
    Vector2 deck = shift(ship.at,side*DECK_X,0);
    Vector2 spot = {f->spot.x-f->step.x*(1-alpha),f->spot.y-f->step.y*(1-alpha)};
    float leave = f->returning ? f->returning : FLYBY_LEAVE, aboard = leave+FLYBY_ABOARD-FLYBY_LEAVE;
    float u = fminf(1,fmaxf(0,(fminf(t,leave)-FLYBY_DIVE)/(FLYBY_HUSH+6-FLYBY_DIVE)));
    float v = fminf(1,fmaxf(0,(t-leave)/(aboard-leave)));
    float dive = ramp(u,0,1), climb = ramp(v,0,1), there = dive*(1-climb);

    // He rises through the planks, and sinks back into them at the end.
    float up = ramp(t,FLYBY_LOOK+4,FLYBY_LOOK+26), down = ramp(t,aboard-4,aboard+14);
    float perch = ship.height+DECK+4*sinf(t*.13f)*up-46*(1-up)-40*down;
    c.flight.fade = ship.fade*ramp(t,FLYBY_LOOK+4,FLYBY_LOOK+22)*(1-down);

    // Fall away behind the ship, then come in low from behind them.
    float swing = sinf(PI*dive)*(1-climb), whirl = sinf(PI*climb)*dive;
    float crouch = accent(t,FLYBY_BOO-8,9);
    c.boo = ramp(t,FLYBY_BOO-4,FLYBY_BOO+2)*(1-ramp(t,FLYBY_BOO+18,FLYBY_BOO+34));
    c.laugh = ramp(t,FLYBY_BOO+22,FLYBY_BOO+32)*(1-ramp(t,FLYBY_LEAVE-4,FLYBY_LEAVE+8));
    if (f->returning) c.boo = c.laugh = 0;
    c.dive = swing;
    Vector2 beside = shift(spot,side*(-BESIDE-11*crouch-26*c.boo),0);
    c.flight.at = shift((Vector2){mix(deck.x,beside.x,there),mix(deck.y,beside.y,there)},
                        side*(-58*swing-22*whirl),0);
    float low = HOVER+3*sinf(t*.17f)-5*accent(u,.86f,.14f);
    c.flight.height = mix(perch,low,there)+22*accent(u,.14f,.14f)*(1-climb);

    // Lean into the dive, pull back, loom, shake with laughter, whirl away upward.
    float age = fmaxf(0,t-FLYBY_BOO);
    c.flight.tilt = 27*accent(u,.42f,.42f)-9*accent(u,.92f,.2f)-13*crouch+9*c.boo+
                    c.laugh*(-7+3*sinf(t*.52f))-12*whirl;
    c.size = 1-.06f*crouch+c.boo*(.42f+.12f*sinf(age*.9f)*expf(-age/7));
    c.stretch = 1+.10f*c.dive-.13f*crouch+.10f*c.boo+.05f*c.laugh*sinf(t*1.05f)+.16f*whirl;
    return c;
}

/* ---- the fright ----------------------------------------------------------- */

bool flyby_fright(const Flyby *f, int who, float alpha, Fright *out)
{
    *out = (Fright){.stretch=1};
    if (!flyby_holds(f,who)) return false;
    float t = f->ticks-1+alpha-FLYBY_BOO;
    float chill = ramp(t,-20,-14)*(1-ramp(t,-2,1));
    float air = fminf(1,fmaxf(0,(t-3)/16)), again = fminf(1,fmaxf(0,(t-20)/9));
    float shaking = ramp(t,1,4)*(1-ramp(t,50,62));
    float sigh = accent(t,69,11), ready = accent(t,83,7);

    out->frame = t;
    out->hop = 46*4*air*(1-air)+9*4*again*(1-again)+5*ready;
    out->shiver = 1.5f*sinf(t*2.4f)*(.35f*chill+shaking);
    out->stretch = 1+.05f*chill-.24f*accent(t,2,3)+.15f*sinf(PI*air)-.19f*accent(t,20,4)-
                   .08f*sigh+.03f*ready;
    out->tilt = .04f*chill+.13f*shaking-.07f*sigh;
    out->arms = ramp(t,1,5)*(1-.55f*ramp(t,20,30))*(1-ramp(t,52,62));
    out->kick = sinf(PI*air);
    out->turned = t >= -9 && t < 74;
    out->scared = t >= 1 && t < 58;
    return true;
}

bool flyby_reward(const Flyby *f, float alpha, Flight *out)
{
    float t = f->ticks-1+alpha-FLYBY_BOO-6;
    *out = (Flight){.left=f->left};
    if (!f->drop || t <= 0) return false;
    // Out of a pocket at the top of the leap, clear of the face. One bounce, and it
    // lies in front of them.
    float fall = fminf(1,t/15), bounce = fminf(1,fmaxf(0,(t-15)/10)), side = f->left ? -1 : 1;
    float slide = .8f*fall+.2f*bounce;
    out->at = shift(f->spot,side*(12+9*slide),13*slide);
    out->height = 46*(1-fall*fall)+34*fall*(1-fall)+10*4*bounce*(1-bounce);
    out->tilt = 540*fall+180*bounce;
    out->path = .6f*fall+.4f*bounce;
    out->fade = 1;
    return true;
}

// World matrices: turn one about a point, stretching it along the vertical.
static void turn(RigMatrix *m, float x, float y, float angle, float stretch)
{
    float c = cosf(angle), s = sinf(angle);
    for (int j = 0; j < 4; ++j) {
        float u = m->m[0][j]-(j == 3 ? x : 0), v = m->m[1][j]-(j == 3 ? y : 0);
        m->m[0][j] = c*u-s*v*stretch+(j == 3 ? x : 0);
        m->m[1][j] = s*u+c*v*stretch+(j == 3 ? y : 0);
    }
}

// A whole arm or leg from its first joint. Models leave out the parts they don't have.
static void limb(const RigData *r, RigMatrix *pose, const char *const parts[4], float angle)
{
    int root = rig_joint(r,parts[0]);
    if (root < 0 || !angle) return;
    float x = pose[root].m[0][3], y = pose[root].m[1][3];
    for (int i = 0; i < 4; ++i) {
        int j = rig_joint(r,parts[i]);
        if (j >= 0) turn(&pose[j],x,y,angle,1);
    }
}

void flyby_pose(const RigData *r, RigMatrix *pose, const Fright *f)
{
    static const char *const arms[2][4] = {
        {"BN_SHOULDER_L","BN_ELBOW_L","BN_WRIST_L","BN_FINGER_L"},
        {"BN_SHOULDER_R","BN_ELBOW_R","BN_WRIST_R","BN_FINGER_R"}
    };
    static const char *const legs[2][4] = {
        {"BN_THIGH_L","BN_KNEE_L","BN_FOOT_L","BN_TOE_L"}, {"BN_THIGH_R","BN_KNEE_R","BN_FOOT_R","BN_TOE_R"}
    };
    float wave = .28f*sinf(f->frame*1.5f), run = sinf(f->frame*1.2f);
    limb(r,pose,arms[0],-f->arms*(1.75f+wave));
    limb(r,pose,arms[1],f->arms*(1.75f-wave));
    float knock = f->scared ? .10f*(1-f->kick)*sinf(f->frame*2.4f) : 0;
    limb(r,pose,legs[0],-f->kick*(.45f+.5f*run)-knock);
    limb(r,pose,legs[1],f->kick*(.45f-.5f*run)+knock);
    for (int i = 0; i < r->bones; ++i) turn(&pose[i],0,0,f->tilt,f->stretch);
}
