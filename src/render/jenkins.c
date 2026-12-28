#include "game.h"
#include "core/boardwalk.h"
#include "core/counter.h"
#include "core/level.h"
#include "render/homes.h"
#include "render/lighting.h"
#include "render/party.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    CRAWL = 100,      // Ticks per cell. Walkers take 18 to 29.
    SHORTEST = 8, LONGEST = 13, // Cells of open street. He needs up to 38 seconds.
    TAIL = 5*SIM_HZ,  // Time for the last ones to catch up before the next encounter.
    PATIENCE = 12*SIM_HZ, FED_UP = 4*SIM_HZ, FOLLOW_SUIT = 3*SIM_HZ/2, // Before pulling out:
                      // alone, in a line, and after somebody else.
    SPREAD = 36,      // Between two who pull out.
    SIGH = SIM_HZ,    // Before a face shows it.
    STUCK = 4*SIM_HZ, LIMIT = 42*SIM_HZ, FADE = 15, POP = 18, LOOK = 10,
    REACH = 32, FIELD = 2*REACH+1, // Around the goal of an errand.
    NEARBY = 13, STRAY = 15, // Cells to the end of the line, and back to the real position.
    LATE = 30*SIM_HZ  // Whoever hasn't caught up by then takes a bubble.
};
// Cells along the street, measured from his seat. The hull is 2.2 cells long.
static const float SLOT = 1.75f, SPACING = 1.3f, PAST = 2.1f, WELL_PAST = 4.5f, NEAR = .01f, SIDESTEP = .055f;

/* ---- geometry ------------------------------------------------------------ */

static float gap(Vector2 a, Vector2 b)
{
    return hypotf(a.x-b.x,a.y-b.y);
}

static bool same(Cell a, Cell b)
{
    return a.x == b.x && a.y == b.y;
}

static Cell nearest(Vector2 p)
{
    return (Cell){(int)roundf(p.x),(int)roundf(p.y)};
}

static bool on_street(const Jenkins *j)
{
    return j->phase == JENKINS_ARRIVING || j->phase == JENKINS_DRIVING;
}

static Cell street_cell(const Jenkins *j, int along, int side)
{
    return (Cell){j->from.x+along*j->dir.x-side*j->dir.y,j->from.y+along*j->dir.y+side*j->dir.x};
}

static Vector2 seat(const Jenkins *j)
{
    return (Vector2){j->from.x+j->at*j->dir.x,j->from.y+j->at*j->dir.y};
}

// Cells ahead of him and to his right.
static Vector2 beside(const Jenkins *j, Vector2 p)
{
    Vector2 c = seat(j);
    float x = p.x-c.x, y = p.y-c.y;
    return (Vector2){x*j->dir.x+y*j->dir.y,y*j->dir.x-x*j->dir.y};
}

static Vector2 sidestep(const Jenkins *j, Vector2 p, float side)
{
    return (Vector2){p.x-side*j->dir.y,p.y+side*j->dir.x};
}

static Vector2 shown(const Jenkins *j, const JenkinsFigure *f)
{
    return sidestep(j,f->at,f->side);
}

// 1 with him, -1 toward him, 0 across the street or standing.
static int bearing(const Jenkins *j, const JenkinsFigure *f)
{
    float along = f->corners ? f->heading.x*j->dir.x+f->heading.y*j->dir.y : 0;
    return along > .5f ? 1 : along < -.5f ? -1 : 0;
}

static bool open_cell(const Game *g, Cell c)
{
    bool open = street_layout(g) ?
        city_owned(g->city,c) && !city_at(g->city,c) && !city_obstacle(g->city,c) :
        day_owned(&g->day,c) && town_at(&g->town,footprints,c) < 0;
    return open && day_clearing(&g->day,c,0) < 0 && day_clearing(&g->day,c,1) < 0;
}

static bool road(const Game *g, Cell c)
{
    return (street_layout(g) ? city_street(g->city,c) : town_inside(c) && g->town.paths[c.y][c.x]) &&
           open_cell(g,c);
}

/* ---- where everybody is shown --------------------------------------------- */

const JenkinsFigure *jenkins_figure(const Game *g, int who)
{
    for (int i = 0; i < g->jenkins.count; ++i)
        if (g->jenkins.figures[i].who == who+1) return &g->jenkins.figures[i];
    return NULL;
}

const JenkinsFigure *jenkins_fish(const Game *g, CityId fish)
{
    for (int i = 0; i < g->jenkins.count; ++i)
        if (fish && g->jenkins.figures[i].fish == fish) return &g->jenkins.figures[i];
    return NULL;
}

Vector2 resident_position(const Game *g, int who)
{
    const JenkinsFigure *f = jenkins_figure(g,who);
    return f ? shown(&g->jenkins,f) : g->walkers[who].position;
}

Vector2 fish_position(const Game *g, const CityHome *h)
{
    const JenkinsFigure *f = jenkins_fish(g,h->fish);
    return f ? shown(&g->jenkins,f) : civilian_position(h);
}

Gait resident_gait(const Game *g, int who)
{
    const JenkinsFigure *f = jenkins_figure(g,who);
    if (f) return f->gait;
    Gait gait = g->gait[who];
    gait.distance += g->jenkins.stride[who];
    return gait;
}

// A fish's stride belongs to its place between two cells, as on a real hop.
bool fish_stride(const Game *g, const JenkinsFigure *f, float *phase)
{
    float x = f->at.x*f->heading.x+f->at.y*f->heading.y;
    x += fabsf(f->side)+f->gait.speed*(float)g->clock.remainder;
    *phase = x-floorf(x);
    return f->gait.speed > 0;
}

bool jenkins_annoys(const Game *g, int who)
{
    const JenkinsFigure *f = jenkins_figure(g,who);
    return f && f->wait >= SIGH;
}

// Nets, pets, instruments and partners stay with the real position.
static bool tied(const Game *g, int who)
{
    const FirstDay *d = &g->day;
    const Walker *w = &g->walkers[who];
    int trip = day_trip(d,who);
    return encounter_holds(g,who) || season_task(d,who) || w->offsite || w->at_work || w->lifting || w->lagoon_guest ||
           w->approach || w->build_site || w->teleport || w->arriving ||
           lagoon_busy(d,who) || beach_busy(d,who) || (trip >= 0 && d->trips[trip].ticks > 0) ||
           day_job(d,who).phase == WORK_OUTSIDE || (who == SPONGEBOB && d->leash.kind) ||
           ((who == SPONGEBOB || who == SANDY) && day_sparring(d)) || (who == PATRICK && d->builder) ||
           (who == SQUIDWARD && g->encounters.retreat) || (who == KRABS && g->coin.left) ||
           ((who == KRABS || who == PLANKTON) && g->encounters.rivals.phase);
}

static bool on_foot(const Game *g, int who)
{
    return resident_available(g,who) && !tied(g,who);
}

static bool outdoors(const CityHome *h)
{
    return h && !h->construction && (h->phase == HOUSE_STROLL || h->phase == HOUSE_RETURN);
}

// Nobody with somewhere to be waits for him if there's a way around.
static bool busy(const Game *g, int who, CityId fish)
{
    if (fish) {
        const CityHome *h = city_address(g->city,fish);
        return !h || h->phase != HOUSE_STROLL || counter_assigned(g->city,fish);
    }
    return g->walkers[who].phase != STROLL || g->day.visits[who] || day_working(&g->day,who) ||
           outing_busy(&g->day,who) || g->lagoon_walker == who+1;
}

// A meal, a gift or a chat stops the shown figure as well.
static bool posing(const Game *g, const JenkinsFigure *f)
{
    if (f->fish) {
        const CityHome *h = city_address(g->city,f->fish);
        return h && h->wish.eating > 0;
    }
    int who = f->who-1;
    return reacting(g,who) || (who == SQUIDWARD && g->clarinet_left) ||
           (g->focus_left > 0 && g->focus_who == who);
}

/* ---- trails --------------------------------------------------------------- */

static float trail_length(const JenkinsFigure *f)
{
    float sum = 0;
    Vector2 a = f->at;
    for (int i = 0; i < f->corners; ++i) {
        sum += gap(a,f->trail[i]);
        a = f->trail[i];
    }
    return sum;
}

static bool on_way(Vector2 a, Vector2 b, Vector2 p)
{
    float n = gap(a,b);
    if (n < NEAR) return gap(a,p) < NEAR;
    float x = (b.x-a.x)/n, y = (b.y-a.y)/n;
    float along = (p.x-a.x)*x+(p.y-a.y)*y, off = (p.x-a.x)*y-(p.y-a.y)*x;
    return fabsf(off) < NEAR && along > -NEAR && along < n+NEAR;
}

// Where a later leg c-d comes back to a leg a-b, as far along it as possible.
static bool meet(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Vector2 *at)
{
    *at = (Vector2){fmaxf(fminf(a.x,b.x),fminf(fmaxf(a.x,b.x),d.x)),
                    fmaxf(fminf(a.y,b.y),fminf(fmaxf(a.y,b.y),d.y))};
    return on_way(c,d,*at);
}

// Skip the detours of someone who has crossed his own trail since.
static void shorten(JenkinsFigure *f)
{
    Vector2 a = f->at, p;
    for (int i = 0; i < f->corners; ++i) {
        for (int k = f->corners-1; k > i; --k) {
            if (!meet(a,f->trail[i],f->trail[k-1],f->trail[k],&p)) continue;
            if (k == i+1 && gap(p,f->trail[i]) < NEAR) break; // Just the corner between them.
            f->trail[i] = p;
            f->corners -= k-i-1;
            memmove(f->trail+i+1,f->trail+k,(f->corners-i-1)*sizeof *f->trail);
            break;
        }
        a = f->trail[i];
    }
}

// Real steps go straight from cell to cell, so a trail only needs corners.
// In the queue keep the whole trail: turning back early would end the jam.
static bool extend(JenkinsFigure *f, Vector2 p, bool patient)
{
    int n = f->corners;
    Vector2 a = n > 1 ? f->trail[n-2] : f->at, b = n ? f->trail[n-1] : a;
    float x = b.x-a.x, y = b.y-a.y, dx = p.x-b.x, dy = p.y-b.y;
    if (hypotf(dx,dy) < .0001f) return true;
    if (n && fabsf(x*dy-y*dx) < .00001f && (x*dx+y*dy >= 0 || !patient)) f->trail[n-1] = p;
    else if (n < JENKINS_TRAIL) f->trail[f->corners++] = p;
    else return false;
    if (!patient) shorten(f);
    return true;
}

static Vector2 toward(Vector2 a, Vector2 b, float way)
{
    float n = gap(a,b);
    return n > 0 ? (Vector2){a.x+(b.x-a.x)*way/n,a.y+(b.y-a.y)*way/n} : b;
}

// Where he'd be this much further on. Returns the number of corners passed.
static int ahead(const JenkinsFigure *f, float way, Vector2 *at)
{
    int i = 0;
    *at = f->at;
    while (i < f->corners) {
        float leg = gap(*at,f->trail[i]);
        if (leg > way+.00001f) {
            *at = toward(*at,f->trail[i],way);
            break;
        }
        way -= leg;
        *at = f->trail[i++];
    }
    return i;
}

static void follow_trail(JenkinsFigure *f, float way)
{
    int passed = ahead(f,way,&f->at);
    f->corners -= passed;
    memmove(f->trail,f->trail+passed,f->corners*sizeof *f->trail);
}

// What's left of a leg after rounding turns nobody around.
static void face_corner(JenkinsFigure *f)
{
    for (int i = 0; i < f->corners; ++i) {
        float n = gap(f->at,f->trail[i]);
        if (n < 2*NEAR) continue;
        f->heading = (Vector2){(f->trail[i].x-f->at.x)/n,(f->trail[i].y-f->at.y)/n};
        return;
    }
}

// A change of cell marks a corner on the real walk.
static bool track(const Game *g, JenkinsFigure *f)
{
    Vector2 to;
    Cell cell;
    if (f->fish) {
        const CityHome *h = city_address(g->city,f->fish);
        if (!outdoors(h)) return false;
        to = civilian_position(h);
        cell = h->cell;
    } else {
        if (!on_foot(g,f->who-1)) return false;
        to = g->walkers[f->who-1].position;
        cell = g->walkers[f->who-1].cell;
    }
    Vector2 turn = same(cell,f->cell) ? to : (Vector2){cell.x,cell.y};
    float way = gap(f->real,turn)+gap(turn,to);
    if (way > .25f) return false; // Not a step: he was moved.
    if (way > .02f) f->pace = way;
    bool patient = f->place >= 0 && (!g->jenkins.passing || f->wait < FOLLOW_SUIT);
    f->cell = cell;
    f->real = to;
    return f->errand || (extend(f,turn,patient) && extend(f,to,patient));
}

static void puff(Jenkins *j, Vector2 at)
{
    int oldest = 0;
    for (int i = 1; i < JENKINS_PUFFS; ++i)
        if (j->puffs[i].left < j->puffs[oldest].left) oldest = i;
    j->puffs[oldest].at = at;
    j->puffs[oldest].left = POP;
}

// Back to the real position. A bubble covers whatever distance is left.
static void drop(Game *g, int i)
{
    Jenkins *j = &g->jenkins;
    JenkinsFigure *f = &j->figures[i];
    Vector2 at = shown(j,f);
    if (gap(at,f->real) > .3f) {
        puff(j,at);
        puff(j,f->real);
    }
    if (f->who) j->stride[f->who-1] = fmodf(f->gait.distance-g->gait[f->who-1].distance+4800,2400);
    *f = j->figures[--j->count];
}

/* ---- the queue ------------------------------------------------------------ */

// How deep a point lies in the space he keeps around the boat, in cells.
static float inside(const Jenkins *j, Vector2 p, bool crossing)
{
    Vector2 b = beside(j,p);
    return fminf((crossing ? 1.45f : 1.7f)-fabsf(b.x),.95f-fabsf(b.y));
}

// Never step into the boat, a house or the line. Stepping away always works.
static bool barred(const Game *g, const JenkinsFigure *f, Vector2 at, float side)
{
    const Jenkins *j = &g->jenkins;
    Vector2 from = shown(j,f), to = sidestep(j,at,side);
    if (fabsf(side) > .5f && !open_cell(g,nearest(to)) && open_cell(g,nearest(from))) return true;
    if (!on_street(j)) return false;
    bool crossing = !bearing(j,f);
    float deep = inside(j,to,crossing);
    if (deep > 0 && deep > inside(j,from,crossing)+.0001f) return true;
    for (int i = 0; f->place < 0 && i < j->count; ++i) {
        const JenkinsFigure *other = &j->figures[i];
        if (other == f || other->place < 0) continue;
        Vector2 p = shown(j,other);
        if (gap(to,p) < (crossing ? .55f : .9f) && gap(to,p) < gap(from,p)) return true;
    }
    return false;
}

// The side he can use between two points along the street: left first, zero if
// it's blocked. Someone ahead on the same way around is no obstacle.
static int open_side(const Game *g, const JenkinsFigure *f, float from, float to)
{
    const Jenkins *j = &g->jenkins;
    float x = beside(j,f->at).x;
    int way = bearing(j,f);
    for (int side = -1; side <= 1; side += 2) {
        bool clear = true;
        for (int i = (int)floorf(j->at+from); clear && i <= (int)ceilf(j->at+to); ++i)
            clear = open_cell(g,street_cell(j,i,side));
        for (int i = 0; clear && i < j->count; ++i) {
            const JenkinsFigure *other = &j->figures[i];
            Vector2 p = beside(j,shown(j,other));
            if (other == f || fabsf(p.y-side) > .6f || p.x < from-.8f || p.x > to+1.5f) continue;
            clear = way && bearing(j,other) == way && (p.x-x)*way > .9f;
        }
        if (clear) return side;
    }
    return 0;
}

// Pulling out only helps someone whose way goes on beyond the bow.
static bool leads_past(const Game *g, const JenkinsFigure *f)
{
    const Jenkins *j = &g->jenkins;
    if (bearing(j,f) != 1) return false;
    if (beside(j,f->trail[0]).x > PAST+.5f) return true;
    if (f->corners > 1) return false;
    if (f->fish) return busy(g,0,f->fish);
    const Walker *w = &g->walkers[f->who-1];
    Cell c = w->cell;
    for (int n = w->remaining; n > 0 && n <= TOWN_SIZE*TOWN_SIZE; --n) {
        if (!same(w->route[n-1],(Cell){c.x+j->dir.x,c.y+j->dir.y})) break;
        c = w->route[n-1];
    }
    return beside(j,(Vector2){c.x,c.y}).x > PAST+.5f;
}

static void line_up(Game *g)
{
    Jenkins *j = &g->jenkins;
    float x[JENKINS_FIGURES];
    for (int i = 0; i < j->count; ++i) {
        JenkinsFigure *f = &j->figures[i];
        Vector2 b = beside(j,f->at);
        // The critic must reach his inspection spot on cue, even if he was
        // already in the line when the player sent him.
        bool waits = on_street(j) && !critic_busy(&g->day,f->who-1) &&
                     !f->lane && fabsf(f->side) < .5f && fabsf(b.y) < .5f &&
                     b.x < -1 && b.x > -10 && bearing(j,f) == 1;
        x[i] = b.x;
        f->place = waits ? 0 : -1;
    }
    for (int i = 0; i < j->count; ++i)
        for (int k = 0; j->figures[i].place >= 0 && k < j->count; ++k)
            if (j->figures[k].place >= 0 && (x[k] > x[i] || (x[k] == x[i] && k < i)))
                ++j->figures[i].place;
}

static const JenkinsFigure *in_line(const Jenkins *j, int place)
{
    for (int i = 0; place >= 0 && i < j->count; ++i)
        if (j->figures[i].place == place) return &j->figures[i];
    return NULL;
}

// Cells until he has to stop: behind the boat or behind the one ahead.
static float room_ahead(const Jenkins *j, const JenkinsFigure *f)
{
    const JenkinsFigure *next = in_line(j,f->place-1);
    return (next ? beside(j,next->at).x-SPACING : -SLOT)-beside(j,f->at).x;
}

// Two who stroll up close together don't wait for each other yet.
static bool arrived(const Jenkins *j, const JenkinsFigure *f, float distance)
{
    const JenkinsFigure *next = in_line(j,f->place-1);
    return room_ahead(j,f) < distance && (!next || next->wait);
}

// Four may wait. A side street or doorway can also put a newcomer in
// the middle of the line, displacing the fourth or pinning two together.
static bool overfull(const Jenkins *j)
{
    for (int i = 0; i < j->count; ++i) {
        const JenkinsFigure *f = &j->figures[i];
        if (f->place >= JENKINS_QUEUE && (f->wait || arrived(j,f,.7f))) return true;
        if (f->place > 0 && f->wait && room_ahead(j,f) < .6f-SPACING) return true;
    }
    return false;
}

// The line loses its patience once everyone is there and has had a look.
static bool fed_up(const Jenkins *j)
{
    int line = 0, coming = 0, longest = 0, shortest = PATIENCE;
    for (int i = 0; i < j->count; ++i) {
        const JenkinsFigure *f = &j->figures[i];
        coming += f->errand && f->place < 0 && !f->lane;
        if (f->place < 0) continue;
        ++line;
        if (f->wait > longest) longest = f->wait;
        if (f->wait < shortest) shortest = f->wait;
    }
    if (!line) return false;
    // The whole line still has to get past him before the end of the street.
    if ((j->length-1.6f-j->at)*CRAWL < 5*SIM_HZ+line*3*SIM_HZ/2) return longest >= FOLLOW_SUIT;
    if (coming && line < JENKINS_QUEUE) return false;
    return shortest >= FED_UP && (line > 1 || longest >= PATIENCE);
}

// Then they pass him one after the other, from the front.
static void pull_out(Game *g)
{
    Jenkins *j = &g->jenkins;
    if (j->gap) --j->gap;
    bool line = false;
    JenkinsFigure *next = NULL;
    for (int i = 0; i < j->count; ++i) {
        JenkinsFigure *f = &j->figures[i];
        line |= f->place >= 0;
        if (f->place < 0 || f->wait < FOLLOW_SUIT || !leads_past(g,f)) continue;
        if (!next || f->place < next->place) next = f;
    }
    j->passing = line && (j->passing || fed_up(j));
    if (!j->passing || !next || j->gap || j->phase != JENKINS_DRIVING) return;
    next->lane = open_side(g,next,beside(j,next->at).x,PAST+1.5f);
    if (!next->lane) return;
    next->place = -1;
    j->gap = SPREAD;
}

static bool lane_free(const Jenkins *j, const JenkinsFigure *f)
{
    float x = beside(j,f->at).x;
    for (int i = 0; i < j->count; ++i) {
        Vector2 p = beside(j,shown(j,&j->figures[i]));
        if (&j->figures[i] != f && fabsf(p.y) < .5f && fabsf(p.x-x) < 1.1f) return false;
    }
    return true;
}

static void pick_lane(const Game *g, JenkinsFigure *f)
{
    const Jenkins *j = &g->jenkins;
    Vector2 b = beside(j,f->at);
    int way = bearing(j,f);
    bool in_way = on_street(j) && fabsf(b.y) < .5f;
    if (f->lane) {
        bool past = way > 0 ? b.x > PAST : b.x < -PAST;
        // The boat has left an overtaker behind who stopped halfway.
        if (b.x < -PAST && fabsf(f->side) > .99f && f->gait.speed == 0) past = true;
        if (!in_way || (past && lane_free(j,f))) f->lane = 0;
        return;
    }
    if (!in_way || (f->corners && !way)) return;
    if (way > 0 && b.x < 0) {
        if (b.x > -4.5f && busy(g,f->who-1,f->fish) && leads_past(g,f))
            f->lane = open_side(g,f,b.x,PAST+1.5f);
    } else if (b.x > 0 && b.x < (way < 0 ? 4.5f : way ? PAST : 3.f)) {
        f->lane = way < 0 ? open_side(g,f,-PAST,b.x) : open_side(g,f,b.x-.6f,b.x+.6f);
    }
}

// Let a gap open, then take a few steps. Nobody creeps along at his speed.
static float queue_step(const Jenkins *j, JenkinsFigure *f, float way)
{
    float left = room_ahead(j,f);
    f->held = left < (f->held ? .5f : .02f);
    if (f->place < JENKINS_QUEUE && arrived(j,f,.6f)) ++f->wait;
    if (f->held) return 0;
    return left < 2 ? fminf(way,fminf(left,1.3f*f->pace)) : way;
}

// The same for whoever has to let the boat or the line go first. Somebody the
// boat has caught up with takes every step he can.
static bool in_the_way(const Game *g, const JenkinsFigure *f, float way)
{
    const Jenkins *j = &g->jenkins;
    Vector2 at;
    ahead(f,way,&at);
    if (barred(g,f,at,f->side)) return true;
    if (!f->held || (on_street(j) && inside(j,shown(j,f),!bearing(j,f)) > 0)) return false;
    ahead(f,.5f,&at);
    return barred(g,f,at,f->side);
}

static void swing(JenkinsFigure *f, Vector2 step)
{
    float length = hypotf(step.x,step.y);
    bool walking = length > .0001f;
    f->gait.step = step;
    f->gait.speed = walking ? length*(f->who ? resident_stride(f->who-1) : 1) : 0;
    f->gait.distance = fmodf(f->gait.distance+f->gait.speed,2400);
    f->gait.weight = fminf(1,fmaxf(0,f->gait.weight+(walking ? .22f : -.16f)));
}

static void move(Game *g, JenkinsFigure *f)
{
    Jenkins *j = &g->jenkins;
    Vector2 before = shown(j,f), step = {0};
    pick_lane(g,f);
    if (f->place < 0) f->wait = 0;
    if (f->rest) --f->rest;
    else if (!posing(g,f)) {
        float side = f->side+fmaxf(-SIDESTEP,fminf(SIDESTEP,f->lane-f->side));
        if (!barred(g,f,f->at,side)) f->side = side;
        // Stroll into the line, step on it past him, and hurry on the way back.
        float behind = trail_length(f);
        float rush = f->errand ? (f->lane ? 1.7f : 1.1f) : fminf(2.5f,1.15f+.25f*behind);
        float way = fminf(behind,rush*f->pace);
        if (f->place >= 0) way = queue_step(j,f,way);
        else f->held = way > 0 && in_the_way(g,f,way);
        if (way > 0 && !f->held) follow_trail(f,way);
        step = (Vector2){shown(j,f).x-before.x,shown(j,f).y-before.y};
        // A lane change on the way doesn't turn him around.
        Vector2 d = f->corners || f->errand ? f->heading : step;
        if (d.x || d.y) {
            f->left = d.x < d.y;
            f->uphill = d.x+d.y < 0;
        }
    }
    swing(f,step);
}

// Caught up, back in his own lane and out of the way.
static bool settled(const Game *g, const JenkinsFigure *f)
{
    const Jenkins *j = &g->jenkins;
    if (f->corners || f->side || f->lane) return false;
    if (f->who && fabsf(f->gait.weight-g->gait[f->who-1].weight) > .01f) return false;
    Vector2 b = beside(j,f->at);
    return !on_street(j) || b.x < -10 || b.x > 7 || fabsf(b.y) > 2.5f;
}

// The cell he reaches with a hop of his plan, counted from zero.
static Vector2 hop_cell(const Walker *w, int n)
{
    Cell c = n < 0 ? w->cell : w->route[w->remaining-1-n];
    return (Vector2){c.x,c.y};
}

static bool step_along(const Walker *w, int n, Cell dir, int hops)
{
    if (n+hops > w->remaining || w->remaining > TOWN_SIZE*TOWN_SIZE) return false;
    for (int i = n; i < n+hops; ++i) {
        Vector2 a = hop_cell(w,i-1), b = hop_cell(w,i);
        if (b.x-a.x != dir.x || b.y-a.y != dir.y) return false;
    }
    return true;
}

static bool stroller(const Game *g, int who)
{
    return (unsigned)g->walkers[who].remaining <= TOWN_SIZE*TOWN_SIZE && on_foot(g,who) &&
           !busy(g,who,0) && !reacting(g,who) && !(who == SQUIDWARD && g->clarinet_left) &&
           !(g->focus_left > 0 && g->focus_who == who);
}

/* ---- errands: strollers nearby who are shown in the line, too -------------- */

typedef struct {
    Cell origin;
    float line; // Cells behind him that nobody walks through.
    short steps[FIELD][FIELD]; // To the goal, or -1 where there's no way.
} Field;

static short *steps_at(Field *field, Cell c)
{
    int x = c.x-field->origin.x, y = c.y-field->origin.y;
    return x < 0 || y < 0 || x >= FIELD || y >= FIELD ? NULL : &field->steps[y][x];
}

static const Cell dirs[] = {{1,0},{0,1},{-1,0},{0,-1}};

// A way may start in the boat's space or in the line, but it never leads there.
static bool closed(const Jenkins *j, const Field *field, Cell c)
{
    Vector2 b = beside(j,(Vector2){c.x,c.y});
    return on_street(j) && fabsf(b.y) <= .5f && b.x >= -field->line && b.x <= 3.4f;
}

// Measure the way to a goal from everywhere around it.
static void survey(const Game *g, Field *field, Cell goal, float line, int limit)
{
    Cell queue[FIELD*FIELD];
    memset(field->steps,-1,sizeof field->steps);
    field->origin = (Cell){goal.x-REACH,goal.y-REACH};
    field->line = line;
    *steps_at(field,goal) = 0;
    queue[0] = goal;
    for (int i = 0, count = 1; i < count; ++i) {
        int distance = *steps_at(field,queue[i])+1;
        if (distance > limit) break;
        for (int k = 0; k < 4; ++k) {
            Cell c = {queue[i].x+dirs[k].x,queue[i].y+dirs[k].y};
            short *steps = steps_at(field,c);
            if (!steps || *steps >= 0 || !open_cell(g,c)) continue;
            *steps = distance;
            if (!closed(&g->jenkins,field,c)) queue[count++] = c;
        }
    }
}

// Follow the survey from a cell, with as few corners as possible.
static bool lead(const Jenkins *j, Field *field, JenkinsFigure *f, Cell from)
{
    short *here = steps_at(field,from);
    if (!here || *here < 0) return false;
    if (!extend(f,(Vector2){from.x,from.y},true)) return false;
    int k = f->heading.x > .5f ? 0 : f->heading.y > .5f ? 1 : f->heading.x < -.5f ? 2 : 3;
    while (*here > 0) {
        Cell to = from;
        for (int turn = 0; turn < 4; ++turn, k = (k+1)%4) {
            to = (Cell){from.x+dirs[k].x,from.y+dirs[k].y};
            const short *next = steps_at(field,to);
            if (next && *next == *here-1 && (!*next || !closed(j,field,to))) break;
        }
        from = to;
        here = steps_at(field,to);
        if (!extend(f,(Vector2){to.x,to.y},true)) return false;
    }
    return true;
}

// The line leaves no room to turn around. Whoever is called out of it steps
// aside first, where the way back is shorter.
static Cell step_out(const Jenkins *j, Field *field, JenkinsFigure *f)
{
    Cell from = nearest(f->at);
    int shortest = INT_MAX;
    for (int side = -1; on_street(j) && f->place >= 0 && side <= 1; side += 2) {
        Vector2 out = sidestep(j,f->at,side);
        const short *steps = steps_at(field,nearest(out));
        if (!steps || *steps < 0 || *steps >= shortest) continue;
        shortest = *steps;
        from = nearest(out);
        f->trail[0] = out;
        f->corners = 1;
    }
    return from;
}

// Done with him: back to the real position. False if there's no way.
static bool head_back(const Game *g, JenkinsFigure *f)
{
    const Jenkins *j = &g->jenkins;
    Field field;
    survey(g,&field,f->cell,SLOT+SPACING*JENKINS_QUEUE,FIELD*FIELD);
    f->errand = false;
    if (f->lane || f->side) f->at = shown(j,f);
    f->side = 0;
    f->lane = 0;
    f->corners = 0;
    return lead(j,&field,f,step_out(j,&field,f)) && extend(f,f->real,false);
}

static bool within_reach(const Jenkins *j, Vector2 p)
{
    Vector2 b = beside(j,p);
    return b.x > -9 && b.x < 6 && fabsf(b.y) < (fabsf(b.x) < 3 ? 2.2f : 1.3f);
}

static JenkinsFigure resident_now(const Game *g, int who)
{
    const Walker *w = &g->walkers[who];
    return (JenkinsFigure){.who=who+1,.at=w->position,.real=w->position,.cell=w->cell,.pace=1.f/24,
                           .place=-1,.left=w->left,.uphill=w->uphill,.gait=resident_gait(g,who)};
}

static JenkinsFigure fish_now(const CityHome *h)
{
    Vector2 heading = {h->next.x-h->cell.x,h->next.y-h->cell.y}, at = civilian_position(h);
    return (JenkinsFigure){.fish=h->fish,.at=at,.real=at,.cell=h->cell,.heading=heading,
                           .pace=1.f/HOUSE_STEP,.place=-1,.left=h->left,
                           .gait.speed=(heading.x || heading.y)/(float)HOUSE_STEP};
}

static JenkinsFigure *watch(Game *g, JenkinsFigure f)
{
    Jenkins *j = &g->jenkins;
    if (j->count == JENKINS_FIGURES) return NULL;
    if (f.who) j->stride[f.who-1] = 0;
    j->figures[j->count] = f;
    return &j->figures[j->count++];
}

// Watch everyone who comes near, so nobody ever jumps when it matters.
static void look_around(Game *g)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (on_foot(g,i) && !jenkins_figure(g,i) && within_reach(&g->jenkins,g->walkers[i].position))
            watch(g,resident_now(g,i));
    for (size_t i = 0; i < city_home_count(g->city); ++i) {
        const CityHome *h = city_home(g->city,i);
        if (outdoors(h) && within_reach(&g->jenkins,civilian_position(h)) && !jenkins_fish(g,h->fish))
            watch(g,fish_now(h));
    }
}

static bool idle_fish(const Game *g, const CityHome *h)
{
    return outdoors(h) && !busy(g,0,h->fish) && !h->wish.eating;
}

static bool well_past(const Jenkins *j, Cell c)
{
    return beside(j,(Vector2){c.x,c.y}).x > WELL_PAST-1;
}

// The detour someone would make, or zero if it's too long: into the line, and
// from the bow back to the real way. Whoever is on a trail already keeps it,
// and nobody turns around for a boat behind him.
static float detour(const Jenkins *j, Field *field, const JenkinsFigure *f, Cell from, Vector2 later)
{
    if (f && (f->errand || f->corners > 1 || f->side || f->place >= 0)) return 0;
    if (well_past(j,from)) return 0;
    const short *steps = steps_at(field,from);
    Vector2 b = beside(j,later);
    float back = fabsf(b.x-5)+fabsf(b.y);
    return steps && *steps > 0 && *steps <= NEARBY && back <= STRAY ? *steps+back : 0;
}

// Someone strolling nearby comes along the street. Residents first: they
// make faces.
static void invite(Game *g)
{
    Jenkins *j = &g->jenkins;
    int line = 0;
    for (int i = 0; i < j->count; ++i) line += j->figures[i].errand || j->figures[i].place >= 0;
    float left = (j->length-1.6f-j->at)*CRAWL;
    if (line >= JENKINS_QUEUE || j->passing || j->ticks%(SIM_HZ/2) || left < 9*SIM_HZ) return;
    float end = SLOT+SPACING*line+1;
    Cell goal = street_cell(j,(int)floorf(j->at-end),0);
    if (!open_cell(g,goal)) return;
    Field field;
    survey(g,&field,goal,end-.5f,NEARBY);
    JenkinsFigure best = {0};
    Cell from = {0};
    float shortest = FLT_MAX;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!stroller(g,i)) continue;
        const Walker *w = &g->walkers[i];
        const JenkinsFigure *f = jenkins_figure(g,i);
        Cell next = w->elapsed && w->remaining ? w->route[w->remaining-1] : w->cell;
        // By the time he has passed the boat.
        int hops = w->remaining < 16 ? w->remaining : 16;
        float way = detour(j,&field,f,next,hop_cell(w,hops-1));
        if (!way || way >= shortest) continue;
        shortest = way;
        from = next;
        best = f ? *f : resident_now(g,i);
    }
    for (size_t i = 0; !best.who && i < city_home_count(g->city); ++i) {
        const CityHome *h = city_home(g->city,i);
        if (!outdoors(h) || abs(h->next.x-goal.x)+abs(h->next.y-goal.y) > NEARBY) continue;
        const JenkinsFigure *f = jenkins_fish(g,h->fish);
        float way = detour(j,&field,f,h->next,(Vector2){h->next.x,h->next.y});
        if (!way || way >= shortest || !idle_fish(g,h)) continue;
        shortest = way;
        from = h->next;
        best = f ? *f : fish_now(h);
    }
    if ((!best.who && !best.fish) || *steps_at(&field,from)*24 > left-6*SIM_HZ) return;
    best.errand = true;
    best.corners = 0;
    Cell end_cell = street_cell(j,j->length,0);
    if (!lead(j,&field,&best,from) || !extend(&best,(Vector2){end_cell.x,end_cell.y},true)) return;
    JenkinsFigure *f = (JenkinsFigure *)(best.who ? jenkins_figure(g,best.who-1) : jenkins_fish(g,best.fish));
    if (f) *f = best;
    else watch(g,best);
}

// An errand ends well ahead of him, with the scene, or when something real
// comes up. On the way into the line it isn't worth just any distance.
static bool errand_over(const Game *g, const JenkinsFigure *f)
{
    const Jenkins *j = &g->jenkins;
    if (!on_street(j) || busy(g,f->who-1,f->fish) || !f->corners) return true;
    Vector2 b = beside(j,f->at), p = shown(j,f);
    if (b.x > 0) return b.x > WELL_PAST && !f->lane && !f->side;
    return f->place < 0 && !f->lane && fabsf(p.x-f->real.x)+fabsf(p.y-f->real.y) > STRAY;
}

/* ---- his drive ------------------------------------------------------------ */

static unsigned roll(Jenkins *j, unsigned limit)
{
    unsigned x = j->random;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    j->random = x;
    return x%limit;
}

static void leave(Jenkins *j)
{
    if (!on_street(j)) return;
    j->phase = JENKINS_LEAVING;
    j->ticks = 0;
    // The line gets moving from the front.
    for (int i = 0; i < j->count; ++i)
        if (j->figures[i].place > 0) j->figures[i].rest = 7*j->figures[i].place;
}

static void finish(Jenkins *j)
{
    j->phase = JENKINS_AWAY;
    j->ticks = j->looks = j->stopped = j->gap = 0;
    j->passing = false;
    j->next = (300+roll(j,181))*SIM_HZ;
}

// He keeps away from every movie, class, outing, party and other encounter.
static bool calm(const Game *g)
{
    const FirstDay *d = &g->day;
    const Encounters *e = &g->encounters;
    if (g->tool != BROWSE || g->arrivals || g->replay || party_active(g) || cake_airborne(g) ||
        e->left || e->retreat || e->pending_complaint || e->rivals.phase || g->coin.left ||
        g->police_grin || d->movie || outing_busy(d,SPONGEBOB) || d->outing.ticks ||
        d->school.travel || d->school.ticks || d->leash.ticks || day_sparring(d)) return false;
    for (int i = 0; i < TRIP_COUNT; ++i)
        if (d->trips[i].members && !d->trips[i].fields && d->trips[i].ticks > 0) return false;
    return true;
}

static bool in_front(const Jenkins *j, Vector2 p)
{
    Vector2 b = beside(j,p);
    return b.x > 1 && b.x < PAST && fabsf(b.y) < .75f;
}

// Nets, pets and performers can't step aside for him, so he gives up.
static bool crowded(const Game *g)
{
    const Jenkins *j = &g->jenkins;
    if (j->count == JENKINS_FIGURES) return true;
    const JenkinsFigure *critic = jenkins_figure(g,GENE);
    if (critic && critic->place < 0 && critic->held && critic_walking(&g->day,GENE)) return true;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!resident_available(g,i) || jenkins_figure(g,i)) continue;
        Vector2 b = beside(j,g->walkers[i].position);
        if (b.x > -2.5f && b.x < 3.5f && fabsf(b.y) < .9f) return true;
    }
    return false;
}

static void drive(Game *g, bool parked)
{
    Jenkins *j = &g->jenkins;
    bool yielding = false;
    if (g->winter.visitor) {
        // Stan walks even behind Build. In the 15 ticks it takes to fade
        // he can cover .34 cells and the boat .15. Leave room for both.
        Vector2 b = beside(j,g->winter.position);
        yielding = fabsf(b.x) < PAST && fabsf(b.y) < 1;
        // Moving the shooter can put the start of his new walk right on
        // a fading hull. Keep a step of margin around the 1.2 by .6 limits.
        if (fabsf(b.x) < 1.25f && fabsf(b.y) < .65f) {
            leave(j);
            finish(j);
            return;
        }
    }
    if (parked && !yielding) return;
    ++j->ticks;
    if (j->phase == JENKINS_LEAVING || yielding) {
        j->at += j->step;
        if (on_street(j)) leave(j);
        else if (j->ticks >= FADE) finish(j);
        return;
    }
    if (j->phase == JENKINS_ARRIVING && j->ticks >= FADE) j->phase = JENKINS_DRIVING;
    bool stop = g->gary.visible && !g->gary.transfer && in_front(j,g->gary.position);
    for (int i = 0; i < j->count; ++i) stop |= in_front(j,shown(j,&j->figures[i]));
    j->step = fmaxf(0,fminf(1.f/CRAWL,j->step+(stop ? -.0015f : .0015f)));
    j->at += j->step;
    j->stopped = stop ? j->stopped+1 : 0;
    if (!calm(g) || crowded(g) || j->stopped > STUCK || j->ticks > LIMIT || j->at >= j->length-1.6f ||
        !road(g,street_cell(j,(int)roundf(j->at),0)) || !road(g,street_cell(j,(int)roundf(j->at+1),0)))
        leave(j);
}

// How many of those out for a stroll come up behind him in time, or are
// close enough to be shown in the line?
static int traffic(const Game *g)
{
    const Jenkins *j = &g->jenkins;
    Cell end = street_cell(j,-4,0);
    int count = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        const Walker *w = &g->walkers[i];
        if (!stroller(g,i)) continue;
        if (abs(w->cell.x-end.x)+abs(w->cell.y-end.y) < NEARBY && !well_past(j,w->cell)) {
            ++count;
            continue;
        }
        int stride = w->duration ? w->duration : 24, time = w->rest-w->elapsed;
        for (int n = 0; n+1 < w->remaining; ++n) {
            time += stride;
            float at = (float)time/CRAWL;
            if (at > j->length-4) break;
            if (!step_along(w,n,j->dir,2)) continue;
            Vector2 b = beside(j,hop_cell(w,n));
            if (fabsf(b.y) > .1f || b.x-at < -3 || b.x-at > -1) continue;
            ++count;
            break;
        }
    }
    return count;
}

static bool near_start(const Jenkins *j, Vector2 position)
{
    Vector2 b = beside(j,position);
    return b.x > -2.5f && b.x < 3.5f && fabsf(b.y) < 1.2f;
}

static bool vacant(const Game *g)
{
    const Jenkins *j = &g->jenkins;
    if (g->winter.visitor && near_start(j,g->winter.position)) return false;
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (resident_available(g,i) && near_start(j,g->walkers[i].position)) return false;
    for (size_t i = 0; i < city_home_count(g->city); ++i) {
        const CityHome *h = city_home(g->city,i);
        if (outdoors(h) && near_start(j,civilian_position(h))) return false;
    }
    Vector2 b = beside(j,g->gary.position);
    return !g->gary.visible || b.x < -2.5f || b.x > 4.5f || fabsf(b.y) > 1.2f;
}

// Count the straight run of street, with room to pass on enough of it.
static int street_length(const Game *g, int longest)
{
    const Jenkins *j = &g->jenkins;
    int length = 0, room = 0;
    while (length < longest && road(g,street_cell(j,length,0))) {
        room += open_cell(g,street_cell(j,length,-1)) || open_cell(g,street_cell(j,length,1));
        ++length;
    }
    return 5*room >= 2*length ? length : 0;
}

// He turns up a few cells ahead of someone who is about to walk down a long
// street, where the most others will follow. The next encounter comes when it
// would have, so he has to fit in.
static bool arrive(Game *g)
{
    enum { LEAD = 4, PLAN = 12 };
    Jenkins *j = &g->jenkins;
    const Encounters *e = &g->encounters;
    int longest = 1+(e->quiet-e->deed_window-TAIL)/CRAWL;
    if (longest > LONGEST) longest = LONGEST;
    if (!e->random || longest < SHORTEST || j->count) return false;
    int most = 0;
    struct { Cell from, dir; int length; } best = {0};
    j->at = j->step = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        const Walker *w = &g->walkers[i];
        for (int n = 0; stroller(g,i) && n < PLAN && n < w->remaining; ++n) {
            Vector2 a = hop_cell(w,n-1), b = hop_cell(w,n);
            j->dir = (Cell){b.x-a.x,b.y-a.y};
            if (!step_along(w,n,j->dir,3)) continue;
            j->from = (Cell){a.x+LEAD*j->dir.x,a.y+LEAD*j->dir.y};
            bool street = true;
            for (int k = 1; street && k <= LEAD; ++k) street = road(g,street_cell(j,-k,0));
            j->length = street ? street_length(g,longest) : 0;
            if (j->length < SHORTEST || !vacant(g)) continue;
            int crowd = traffic(g);
            if (crowd < most || (crowd == most && j->length <= best.length)) continue;
            most = crowd;
            best.from = j->from;
            best.dir = j->dir;
            best.length = j->length;
        }
    }
    // Hold out for a proper jam first, but not forever.
    int minutes = j->looks*LOOK/(60*SIM_HZ);
    if (!most || most < (minutes < 2 ? 3 : minutes < 5 ? 2 : 1)) return false;
    j->from = best.from;
    j->dir = best.dir;
    j->length = best.length;
    j->phase = JENKINS_ARRIVING;
    j->ticks = j->looks = 0;
    return true;
}

static void wait_for_him(Game *g)
{
    Jenkins *j = &g->jenkins;
    if (g->panel != NO_PANEL || g->tool != BROWSE) return;
    if (j->next > 0) {
        --j->next;
        return;
    }
    // Keep the opening trio's first errands to themselves.
    bool outgrown = day_expansions(&g->day) > 0 || day_population(&g->day) > 3;
    if (!outgrown || (g->pressed && !g->panning) || g->drag_food >= 0 || g->activity_open || !calm(g)) return;
    if (!arrive(g)) {
        ++j->looks;
        j->next = LOOK;
    }
}

/* ---- called by the game --------------------------------------------------- */

void jenkins_reset(Game *g)
{
    Jenkins *j = &g->jenkins;
    *j = (Jenkins){.random=(g->walk_seed ^ 0x3c6ef372u) | 1u};
    j->next = (240+roll(j,61))*SIM_HZ;
}

// An edit can put a house on any trail.
void jenkins_layout_changed(Game *g)
{
    while (g->jenkins.count) drop(g,g->jenkins.count-1);
    leave(&g->jenkins);
}

// Behind a panel or film, discard even a return trail left after the boat
// has gone. Only a boat still on screen owes a new departure cooldown.
void jenkins_retire(Game *g)
{
    Jenkins *j = &g->jenkins;
    if (j->phase) finish(j);
    j->count = 0;
    memset(j->stride,0,sizeof j->stride);
    memset(j->puffs,0,sizeof j->puffs);
}

void jenkins_step(Game *g)
{
    Jenkins *j = &g->jenkins;
    if (g->mode != STORY) return;
    // Households keep walking behind panels that stop the Story walkers.
    // A frozen line would put them back inside the boat on resumption.
    bool held = walk_held(g);
    if (g->panel == DESTINATION_PANEL || (held && city_home_count(g->city))) {
        jenkins_retire(g);
        return;
    }
    if (held && g->tool == BROWSE) {
        j->step = 0;
        if (j->phase && g->winter.visitor) drive(g,true);
        for (int i = 0; i < j->count; ++i) swing(&j->figures[i],(Vector2){0});
        return;
    }
    for (int i = 0; i < JENKINS_PUFFS; ++i)
        if (j->puffs[i].left) --j->puffs[i].left;
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (g->gait[i].weight <= 0) j->stride[i] = 0;
    if (j->phase) drive(g,false);
    else if (!j->count) wait_for_him(g);
    else if (++j->ticks > LATE) while (j->count) drop(g,j->count-1);
    for (int i = j->count; i-- > 0;) {
        JenkinsFigure *f = &j->figures[i];
        bool real = track(g,f);
        if (critic_walking(&g->day,f->who-1)) f->rest = 0;
        if (real && f->errand && !f->rest && errand_over(g,f)) real = head_back(g,f);
        if (real) face_corner(f);
        else drop(g,i);
    }
    line_up(g);
    if (overfull(j)) {
        leave(j);
        line_up(g);
    }
    pull_out(g);
    for (int i = 0; i < j->count; ++i) move(g,&j->figures[i]);
    for (int i = j->count; i-- > 0;)
        if (settled(g,&j->figures[i])) drop(g,i);
    if (on_street(j)) {
        look_around(g);
        invite(g);
    }
}

/* ---- drawing -------------------------------------------------------------- */

// tools/jenkins_boat.py: two rows of 300x240 cells, toward the viewer and away.
enum { SHEET_W = 300, SHEET_H = 240, HUB_X = 150, HUB_Y = 160, STRIP = SHEET_W/JENKINS_STRIPS };
enum { BOAT, COVER, SIGNAL };
#define BOAT_SCALE .38f

typedef struct {
    Vector2 hub;
    float scale, opacity;
    bool away, flip; // The sheet faces down-left or up-right; flip it for the other street.
} Berth;

static Berth berth(const Game *g)
{
    const Jenkins *j = &g->jenkins;
    float at = j->at-j->step*(1-(float)g->clock.remainder);
    Berth b = {.scale=BOAT_SCALE*zoom_scale(g->camera.zoom),.opacity=1,
               .away=j->dir.x+j->dir.y < 0,.flip=j->dir.x != 0};
    b.hub = cell_screen(g->camera,j->from.x+at*j->dir.x,j->from.y+at*j->dir.y);
    if (j->phase != JENKINS_DRIVING) {
        float t = fminf(1,(j->ticks+(float)g->clock.remainder)/FADE);
        if (j->phase == JENKINS_LEAVING) t = 1-t;
        b.opacity = fminf(1,1.6f*t);
        b.scale *= .72f+.28f*t;
    }
    return b;
}

static Vector2 on_sheet(Berth b, Vector2 p)
{
    float x = (p.x-HUB_X)*b.scale;
    return (Vector2){b.hub.x+(b.flip ? -x : x),b.hub.y+(p.y-HUB_Y)*b.scale};
}

bool jenkins_visible(const Game *g)
{
    if (g->mode != STORY || !g->jenkins.phase) return false;
    Berth b = berth(g);
    Rectangle view = view_bounds();
    float w = SHEET_W*b.scale, h = SHEET_H*b.scale;
    return b.hub.x > view.x-w && b.hub.x < view.x+view.width+w &&
           b.hub.y > view.y-h && b.hub.y < view.y+view.height+h;
}

// It has been on since he learned to drive. He never turns.
static bool blinking(const Game *g)
{
    return g->jenkins.phase == JENKINS_DRIVING && g->clock.ticks%24 < 12;
}

bool jenkins_signal(const Game *g, Vector2 *lamp)
{
    if (!jenkins_visible(g) || !blinking(g)) return false;
    Berth b = berth(g);
    *lamp = on_sheet(b,b.away ? (Vector2){99,163} : (Vector2){123,160});
    return true;
}

// The hull lies along the street: each slice sorts by the ground below it.
double jenkins_depth(const Game *g, int strip)
{
    const Jenkins *j = &g->jenkins;
    float x = ((strip+.5f)*STRIP-HUB_X)*BOAT_SCALE/32;
    return 2*((double)j->from.x+j->from.y+j->at*(j->dir.x+j->dir.y)-x);
}

// He nods off at the wheel and starts up again, most of all when somebody
// stands in front of the bow. In the clip he swallows with his eyes shut, and
// then he beams.
float jenkins_frame(const Game *g)
{
    enum { SHUT = 38, GRIN = 60 };
    float t = (float)(g->clock.ticks%(9*SIM_HZ)+g->clock.remainder)/SIM_HZ;
    float sleep = g->jenkins.stopped ? 0 : fmaxf(0,fminf(1,fminf((t-2.6f)/1.2f,(8.2f-t)/.4f)));
    return GRIN+(SHUT-GRIN)*sleep+3*sinf(2*PI*t/3);
}

static void sheet(const Art *art, Berth b, int strip, int column, Color tint)
{
    float left = strip*STRIP, right = left+STRIP;
    Rectangle src = {column*SHEET_W+left,b.away*SHEET_H,b.flip ? -STRIP : STRIP,SHEET_H};
    Vector2 a = on_sheet(b,(Vector2){b.flip ? right : left,0});
    Vector2 c = on_sheet(b,(Vector2){b.flip ? left : right,SHEET_H});
    DrawTexturePro(art->jenkins_boat,src,(Rectangle){a.x,a.y,c.x-a.x,c.y-a.y},(Vector2){0},0,tint);
}

// Whatever the hull has to hide of him ends above its keel. From behind, the
// tip of his beard would lie on the floor beside the seat.
static void driver(const Art *art, Berth b, int strip, Color tint)
{
    Vector2 seat = on_sheet(b,b.away ? (Vector2){126,211} : (Vector2){174,213});
    float a = on_sheet(b,(Vector2){strip*STRIP,0}).x, c = on_sheet(b,(Vector2){(strip+1)*STRIP,0}).x;
    draw_driver(art,seat,b.scale/BOAT_SCALE,b.away == b.flip,fminf(a,c),fmaxf(a,c),b.away ? 38 : 26,tint);
}

// Small clouds pop out of the tailpipe, drift back and shrink away. Opaque
// like the rest of the town, so their outlines don't show through.
static void exhaust(const Game *g, Berth b)
{
    if (b.opacity < 1) return;
    Vector2 pipe = on_sheet(b,b.away ? (Vector2){53,204} : (Vector2){262,112});
    float z = b.scale/BOAT_SCALE, side = b.flip != b.away ? -1 : 1;
    float now = (float)(g->clock.ticks%(3*SIM_HZ)+g->clock.remainder)/SIM_HZ;
    for (int i = 0; i < 3; ++i) {
        float age = fmodf(now/1.5f+i/3.f,1);
        float r = z*5*fminf(1,.3f+4*age)*sqrtf(1-age*age);
        Vector2 p = {pipe.x+side*z*(3+20*age),pipe.y-z*(1+13*age*age)};
        Vector2 q = {p.x+side*.95f*r,p.y+.3f*r}, top = {p.x+side*.35f*r,p.y-.55f*r};
        const Color ink = {70,78,88,255}, smoke = {158,167,174,255}, light = {196,203,207,255};
        if (r < .8f*z) continue;
        DrawCircleV(p,r+z,ink);
        DrawCircleV(q,.62f*r+z,ink);
        DrawCircleV(top,.6f*r+z,ink);
        DrawCircleV(p,r,smoke);
        DrawCircleV(q,.62f*r,smoke);
        DrawCircleV(top,.6f*r,light);
    }
}

static void bubbles(const Art *art, Vector2 p, float spread, float size, float t)
{
    Texture2D tex = art->ui[UI_BUBBLE];
    for (int i = 0; i < 9; ++i) {
        float a = 2*PI*i/9, r = size*(4+i%3*1.6f);
        Vector2 q = {p.x+spread*(.35f+.65f*t)*cosf(a),p.y-spread*(.42f+.35f*t)*(.8f+.75f*sinf(a))};
        DrawTexturePro(tex,(Rectangle){0,0,tex.width,tex.height},(Rectangle){q.x-r,q.y-r,2*r,2*r},
                       (Vector2){0},0,Fade(WHITE,.88f*sinf(PI*t)));
    }
}

void draw_jenkins(const Game *g, const Art *art, int strip, bool mask)
{
    const Jenkins *j = &g->jenkins;
    Berth b = berth(g);
    Color tint = Fade(WHITE,b.opacity);
    // The old engine shakes the hull, more so while he idles.
    float now = (float)(g->clock.ticks%(60*SIM_HZ)+g->clock.remainder)/SIM_HZ;
    b.hub.y += b.scale*((j->stopped ? 1.5f : .9f)*sinf(now*41)+1.1f*sinf(now*2.3f));
    // Slice 0 is the closest one in every direction. On the way toward the
    // viewer the tailpipe is behind the hull.
    if (!mask && strip == JENKINS_STRIPS-1 && !b.away) exhaust(g,b);
    sheet(art,b,strip,BOAT,tint);
    if (!mask) BeginShaderMode(art->cast->resolve);
    driver(art,b,strip,tint);
    if (!mask) EndShaderMode();
    sheet(art,b,strip,COVER,tint);
    if (mask) return;
    if (blinking(g)) sheet(art,b,strip,SIGNAL,tint);
    if (strip) return;
    if (b.away) exhaust(g,b);
    if (j->phase != JENKINS_DRIVING) {
        float t = fminf(1,(j->ticks+(float)g->clock.remainder)/FADE);
        bubbles(art,b.hub,58*zoom_scale(g->camera.zoom),1.5f*zoom_scale(g->camera.zoom),t);
    }
}

// Once more over the dark street, if nothing in front hides the lamp.
void draw_jenkins_signal(const Game *g, const Art *art, float night)
{
    Berth b = berth(g);
    for (int i = 0; i < JENKINS_STRIPS; ++i) sheet(art,b,i,SIGNAL,Fade(WHITE,.9f*night));
}

bool jenkins_covers(const Game *g, Vector2 p, double depth)
{
    if (!jenkins_visible(g)) return false;
    Berth b = berth(g);
    for (int i = 0; i < JENKINS_STRIPS; ++i) {
        Vector2 a = on_sheet(b,(Vector2){i*STRIP,20}), c = on_sheet(b,(Vector2){(i+1)*STRIP,190});
        if (jenkins_depth(g,i) > depth && p.x >= fminf(a.x,c.x) && p.x < fmaxf(a.x,c.x) &&
            p.y >= a.y && p.y < c.y) return true;
    }
    return false;
}

void draw_jenkins_puffs(const Game *g, const Art *art)
{
    float z = zoom_scale(g->camera.zoom);
    for (int i = 0; i < JENKINS_PUFFS; ++i) {
        if (!g->jenkins.puffs[i].left) continue;
        Vector2 at = g->jenkins.puffs[i].at, p = cell_screen(g->camera,at.x,at.y);
        float t = 1-(g->jenkins.puffs[i].left-(float)g->clock.remainder)/POP;
        bubbles(art,p,34*z,z,fmaxf(0,t));
    }
}
