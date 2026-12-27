#include "game.h"
#include "core/boardwalk.h"
#include "core/city_route.h"
#include "core/level.h"
#include "core/rides.h"
#include "core/streets.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const struct { float stroll_seconds; int return_ticks; } pace[RESIDENT_COUNT] = {
    [KRABS] = {.89f,24}, [SPONGEBOB] = {.66f,18}, [DAVE] = {.78f,21},
    [PATRICK] = {.96f,26}, [SQUIDWARD] = {.83f,22}, [SANDY] = {.69f,19},
    [JUDY] = {.76f,20}, [HARRY] = {.85f,23}, [PLANKTON] = {.71f,19},
    [LARRY] = {.74f,20}, [PUFF] = {.88f,24},
    [BOT_RED] = {.75f,20}, [BOT_GREEN] = {.70f,19}, [BOT_BLUE] = {.80f,22},
    [OFFICER_TALL] = {.72f,19}, [OFFICER_SHORT] = {.81f,22}, [NEPTUNE] = {.83f,22},
    [PEARL] = {.8f,21}, [GENE] = {.84f,23}, [MAN_RAY] = {.76f,20},
    [FRANK] = {.85f,23}, [MARTHA] = {.76f,20}, [TOMMY] = {.78f,21},
    [BILL] = {.87f,24}, [SQUILLIAM] = {.5f,15}, [KEVIN] = {.67f,18}, [REG] = {.66f,18},
    [JOHN] = {.85f,23}, [SUSIE] = {.76f,20}, [TYLER] = {.78f,21},
    [SOPHIE] = {.76f,20}, [LENNY] = {.87f,24}, [BOB] = {.78f,21}
};

typedef struct { Object house; int facing; } Destination;

static Destination destination(const Game *g, int who);
static Vector2 door(Destination target);
static void stage_spar(Game *g);
static void stage_parade(Game *g);
static void stage_builder(Game *g);
static void stage_lagoon(Game *g, int who);
static void stage_critic(Game *g);
static bool clear_mark(const Game *g, int who, Cell c);
static bool stroll_free(const Game *g, int who);

static bool partner(int who)
{
    return who == SPONGEBOB || who == SANDY;
}

static bool roaming(const Game *g, int who)
{
    return g->day.work[who].phase == WORK_OUTSIDE ||
           (who == SPONGEBOB && g->day.leash.ticks > 0);
}

static Vector2 lot_center(const Game *g, int who)
{
    Destination home = destination(g,who);
    Footprint f = oriented(footprints[home.house.kind],home.facing);
    // One pixel past the middle, so that the stand is drawn before Kevin.
    float past = who == KEVIN ? .03f : 0;
    return (Vector2){home.house.x+(f.w-1)*.5f+past,home.house.y+(f.h-1)*.5f+past};
}

// Kevin and Reg look out for whoever comes down the street.
static void face_street(Game *g, int who)
{
    int facing = destination(g,who).facing;
    g->walkers[who].left = facing == 1 || facing == 2;
}

// Patrick lifts his rock and Kevin sells ointment in the middle of their lots.
static void stand_on_lot(Game *g, int who)
{
    Walker *w = &g->walkers[who];
    w->lifting = true;
    w->phase = STROLL;
    w->position = lot_center(g,who);
    if (who == KEVIN) face_street(g,who);
    w->teleport = false;
    w->doorway = 0;
}

static void stand_guard(Game *g);

static bool offsite(const FirstDay *day, int who)
{
    // Groups away from the street don't reserve their interrupted hops.
    return day_away(day,who) && day_job(day,who).phase != WORK_INSIDE;
}

static bool museum_trip(const FirstDay *day, int who)
{
    return day->school.kind == FIELD_TRIP && school_busy(day,who);
}

static int work_venue(const FirstDay *d, int who)
{
    if (contest_member(d,who) || allowance_member(d,who) || critic_busy(d,who)) return -1;
    if (who == BILL || who == LENNY) return -1; // They go there for the Krabby Patties.
    if (who == JUDY && d->museum_visit) return MUSEUM_LOT+1;
    if (who == DAVE && d->movie) return CINEMA_LOT+1;
    return 0;
}

static bool use_door_route(const FirstDay *d, int who)
{
    // The Jail's double doors project past the wall onto a particular step.
    // Kevin's fence is as wide, with one opening under the banner.
    if (who == MAN_RAY || who == KEVIN) return true;
    // Keep Dave's ordinary street route when he has the theater to himself.
    if (who == DAVE)
        return d->movie && d->work[DAVE].phase == WORK_GOING &&
               (d->gene_joined || d->outing.kind == MOVIE_NIGHT);
    // Bill and Lenny take the door route only when heading to the restaurant.
    if ((who == BILL || who == LENNY) && d->work[who].phase == WORK_GOING) return true;
    return is_officer(who) || outing_busy(d,who) || contest_member(d,who) || allowance_member(d,who) ||
           who == GENE || who == NEPTUNE || (who == JUDY && d->museum_visit);
}

static void enter_venue(Game *g, int who, int lot)
{
    Walker *w = &g->walkers[who];
    w->remaining = w->elapsed = w->rest = w->passing = w->approach = 0;
    w->offsite = w->teleport = false;
    w->outing_wait = w->outing_delay = 0;
    w->venue = lot+1;
    w->at_work = true;
    w->phase = ENTER_HOUSE;
    w->doorway = DOOR_TICKS;
    w->position = door(destination(g,who));
}

static unsigned random_below(unsigned *seed, unsigned limit)
{
    unsigned x = *seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *seed = x;
    return x % limit;
}

static unsigned roll(Walker *w, unsigned limit)
{
    return random_below(&w->random,limit);
}

static int lagoon_quiet(Game *g)
{
    return (150+random_below(&g->lagoon_seed,121))*SIM_HZ;
}

// At the foot of the wheel, or between the two bamboo posts of the coaster.
static Vector2 ride_door(const Ride *r)
{
    Vector2 d = r->kind == FERRIS_WHEEL ? (Vector2){1,1} : (Vector2){4.34f,2.47f};
    if (r->facing & 1) d = (Vector2){d.y,d.x};
    return (Vector2){r->at.x+d.x,r->at.y+d.y};
}

static void enter_ride(Walker *w, const Ride *r)
{
    w->remaining = w->elapsed = w->rest = w->passing = w->approach = 0;
    w->more_hops = w->offsite = w->teleport = false;
    w->ride = (int)r->kind+1;
    w->phase = ENTER_HOUSE;
    w->doorway = DOOR_TICKS;
    w->cell = ride_step(r->kind,r->at,r->facing);
    w->position = ride_door(r);
}

// Where the current doorway fades out or in. A ride can move as soon as its
// visitor is off, so this is never kept.
static Vector2 entrance(const Game *g, int who)
{
    const Walker *w = &g->walkers[who];
    const Ride *ride = w->ride ? city_ride_kind(g->city,(RideKind)(w->ride-1)) : NULL;
    if (ride) return ride_door(ride);
    // Patrick crawls under his rock. Kevin takes the opening of his fence.
    return who == PATRICK && w->lifting ? lot_center(g,who) : door(destination(g,who));
}

void walk_reset(Game *g)
{
    g->lagoon_walker = 0;
    g->beach_blocked = 0;
    g->lagoon_seed = (g->walk_seed ^ 0x6a09e667u) | 1u;
    g->lagoon_delay = g->day.lagoon.phase == LAGOON_HOME ?
                      (45+(int)random_below(&g->lagoon_seed,61))*SIM_HZ : lagoon_quiet(g);
    g->encounters.rivals = (Rivalry){0};
    g->encounters.retreat = g->encounters.retreat_wait = 0;
    g->coin = (CoinDash){0};
    g->police_grin = g->police_cooldown = 0;
    g->police_near = false;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        g->gait[i] = (Gait){0};
        if (!day_present(&g->day,i)) {
            g->walkers[i] = (Walker){0};
            continue;
        }
        Cell c = g->neighbors[i];
        g->walkers[i] = (Walker){
            .cell = c, .position = {c.x,c.y},
            .rest = day_working(&g->day,i) || g->day.visits[i] ? 0 : i * SIM_HZ / 5,
            .offsite = offsite(&g->day,i),
            .lagoon_guest = lagoon_busy(&g->day,i) ||
                            (beach_busy(&g->day,i) && g->day.beach.travel != BEACH_APPROACH),
            .random = (g->walk_seed ^ (0x7f4a7c15u + i * 0x9e3779b9u)) | 1u, .breath = i * 2.f
        };
        const Ride *ride = city_rider(g->city,i);
        if (ride && ride->phase == RIDE_ABOARD) {
            enter_ride(&g->walkers[i],ride);
        } else if (g->day.outing.inside & resident_bit(i)) {
            enter_venue(g,i,outing_defs[g->day.outing.kind].lot);
        } else if (museum_trip(&g->day,i)) {
            enter_venue(g,i,MUSEUM_LOT);
        } else if ((i == PATRICK || i == KEVIN) && g->day.work[i].phase == WORK_OUTSIDE) {
            stand_on_lot(g,i);
            g->walkers[i].doorway = DOOR_TICKS;
        } else if (day_job(&g->day,i).phase == WORK_INSIDE || g->day.visits[i] > 0 ||
                   (i == GENE && g->day.critic.phase == CRITIC_LEAVING)) {
            Walker *w = &g->walkers[i];
            w->at_work = g->day.visits[i] <= 0;
            if (w->at_work) w->venue = work_venue(&g->day,i);
            w->phase = ENTER_HOUSE;
            w->doorway = DOOR_TICKS;
            w->position = door(destination(g,i));
        }
    }
    if (day_sparring(&g->day)) stage_spar(g);
    if (g->day.work[PLANKTON].phase == WORK_OUTSIDE) stage_parade(g);
    if (g->day.work[REG].phase == WORK_OUTSIDE) stand_guard(g);
    if (g->day.builder > 0) stage_builder(g);
    stage_critic(g);
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (g->walkers[i].lagoon_guest && day_built(&g->day,LAGOON_LOT)) stage_lagoon(g,i);
    gary_reset(g);
}

// Someone on the way home or to work who has waited a second for others.
static bool held_up(const Game *g, int who)
{
    if (who < 0) return false;
    IndoorJob job = day_job(&g->day,who);
    return g->day.visits[who] < -SIM_HZ || (job.phase == WORK_GOING && job.ticks >= SIM_HZ);
}

// Reserve the untravelled part of each hop, even if a meal freezes it.
// Compare the projected bounds so neither walker relies on the other moving.
static int blocker(const Game *g, int who, Cell a, Cell b, bool shoulder)
{
    Vector2 start = project(a.x,a.y), end = project(b.x,b.y);
    bool crew = g->day.beach.travel == BEACH_APPROACH && beach_busy(&g->day,who);
    IndoorJob job = who < 0 ? (IndoorJob){0} : day_job(&g->day,who);
    bool queued = job.phase == WORK_GOING && job.ticks >= SIM_HZ &&
                  (who == GENE || work_venue(&g->day,who));
    if (who == GENE && g->day.visits[who] < -SIM_HZ) queued = true;
    bool yielded = queued || (crew && g->beach_blocked >= SIM_HZ) ||
                   (who >= 0 && g->walkers[who].outing_delay >= SIM_HZ) ||
                   (who == SQUIDWARD && g->encounters.retreat_wait >= SIM_HZ/2);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        // A prospective escape lane excludes both actors. Once in motion
        // they check each hop individually, including against one another.
        if (who < 0 && (i == KRABS || i == PLANKTON)) continue;
        // Someone indoors reserves a clear doorstep for when they emerge.
        if (i == who || !day_present(&g->day,i)) continue;
        const Walker *other = &g->walkers[i];
        if (other->sign_wait >= SIGN_STEP || (offsite(&g->day,i) && lagoon_gate(g,i) < 0)) continue;
        // Shared entrances stay open. The indoor guest picks a fresh exit
        // on departure, even if a different group has used the stair since.
        if (who >= 0 && (other->at_work || g->day.visits[i] > 0) &&
            (who == KRABS || g->walkers[who].venue || use_door_route(&g->day,who)) &&
            destination(g,who).house.kind == destination(g,i).house.kind) continue;
        // Reserve both landing spots before either partner starts walking.
        bool building = other->build_site && other->build_site == g->day.builder;
        if (building || (other->spar_reserved && day_sparring(&g->day))) {
            Cell c = building ? other->build_mark : other->spar_mark;
            Vector2 mark = project(c.x,c.y);
            if (fminf(fabsf(mark.x-start.x),fabsf(mark.x-end.x)) < 64 &&
                fminf(fabsf(mark.y-start.y),fabsf(mark.y-end.y)) < 96) return i;
        }
        // The doorman keeps to the wall. Whoever walks past only leaves him his
        // own tile, and where the street is no wider, just a second's wait.
        if (i == REG && other->lifting && (a.x != b.x || a.y != b.y)) {
            if (b.x == other->cell.x && b.y == other->cell.y && !yielded && !held_up(g,who)) return i;
            continue;
        }
        Cell d = other->elapsed ? other->route[other->remaining-1] : other->cell;
        // A whole route can be temporarily cut off by a distant pedestrian's
        // six-tile visual buffer. After yielding, allow a single-file pass.
        // Both ends of the other walker's actual stride remain reserved.
        if (yielded) {
            if ((b.x == d.x && b.y == d.y) ||
                (b.x == other->cell.x && b.y == other->cell.y)) return i;
            continue;
        }
        Vector2 q = project(d.x,d.y);
        Vector2 p = other->elapsed ? project(other->position.x,other->position.y) : q;
        if (i == REG && other->lifting) p = q = project(other->post.x,other->post.y);
        float left = fminf(p.x,q.x), right = fmaxf(p.x,q.x);
        float top = fminf(p.y,q.y), bottom = fmaxf(p.y,q.y);
        float dx = fmaxf(left-start.x,start.x-right), dy = fmaxf(top-start.y,start.y-bottom);
        float ex = fmaxf(left-end.x,end.x-right), ey = fmaxf(top-end.y,end.y-bottom);
        // Single file can leave two people closer than any buffer. Either may walk away.
        if (dx < 52 && dy < 46 &&
            hypotf(fmaxf(ex,0),fmaxf(ey,0)) > hypotf(fmaxf(dx,0),fmaxf(dy,0))) continue;
        // A commuter's tighter shoulder can leave either party inside the
        // normal buffer. Allow a step out, still respecting shoulder clearance.
        bool tight = shoulder || crew || (dx < 64 && dy < 96 && (ex >= 64 || ey > dy));
        if (fminf(dx,ex) < (tight ? 52 : 64) && fminf(dy,ey) < (tight ? 46 : 96))
            return i;
    }
    return -1;
}

static bool clear_hop(const Game *g, int who, Cell a, Cell b)
{
    return blocker(g,who,a,b,false) < 0;
}

static const Cell dirs[] = {{1,0},{0,1},{-1,0},{0,-1}};

static bool expanded(const Game *g)
{
    return street_layout(g);
}

static bool clearing(const FirstDay *day, Cell c)
{
    return day_clearing(day,c,0) >= 0 || day_clearing(day,c,1) >= 0;
}

static bool walkable(const Game *g, Cell c)
{
    if (expanded(g))
        return city_owned(g->city,c) && !city_at(g->city,c) && !city_obstacle(g->city,c) &&
               !clearing(&g->day,c);
    return day_owned(&g->day,c) && town_at(&g->town,footprints,c) < 0;
}

static bool paved(const Game *g, Cell c)
{
    if (expanded(g)) return city_street(g->city,c);
    return town_inside(c) && g->town.paths[c.y][c.x];
}

// Keep local searches bounded regardless of how many parcels are owned.
// The original town still uses its full grid and the same search order.
static int window_axis(int center)
{
    if (center < INT_MIN+TOWN_SIZE/2) return INT_MIN;
    if (center > INT_MAX-TOWN_SIZE/2) return INT_MAX-TOWN_SIZE+1;
    return center-TOWN_SIZE/2;
}

static Cell window_origin(const Game *g, Cell center)
{
    if (!expanded(g)) return (Cell){0};
    return (Cell){window_axis(center.x),window_axis(center.y)};
}

static int window_index(Cell origin, Cell c)
{
    unsigned x = (unsigned)c.x-origin.x, y = (unsigned)c.y-origin.y;
    return x < TOWN_SIZE && y < TOWN_SIZE ? (int)(y*TOWN_SIZE+x) : -1;
}

// Door tests for local approaches on either side of a parcel boundary.
static bool beside(Cell c, Destination target)
{
    if ((unsigned)target.house.kind >= MAX_KINDS) return false;
    Footprint f = oriented(footprints[target.house.kind],target.facing);
    int64_t x = (int64_t)c.x-target.house.x, y = (int64_t)c.y-target.house.y;
    return ((x == -1 || x == f.w) && y >= 0 && y < f.h) ||
           ((y == -1 || y == f.h) && x >= 0 && x < f.w);
}

// Kevin's yard is fenced in except for one side. Walk in where it's open.
static bool open_side(Cell c, Destination stand)
{
    int edge = stand.facing & 2 ? -1 : footprints[JELLY_STAND].w;
    return (stand.facing & 1 ? c.y-stand.house.y : c.x-stand.house.x) == edge;
}

static bool at_entrance(Cell c, Destination target)
{
    if (!beside(c,target)) return false;
    if (target.house.kind == JELLY_STAND) return open_side(c,target);
    if (target.facing == 2) return c.x < target.house.x;
    if (target.facing == 3) return c.y < target.house.y;
    return true;
}

static CityRoute trip_route(const Game *g, Cell start, Object house)
{
    return city_route(g->city,start,city_at(g->city,(Cell){house.x,house.y}));
}

// Reserve enough room for a shoulder pass before the very first step.
// Only this prefix belongs to the walker; snapshots stay plain values.
static void copy_leg(Walker *w, CityRoute route)
{
    size_t limit = TOWN_SIZE*TOWN_SIZE - (2*WALK_RANGE+1)*(2*WALK_RANGE+1);
    size_t n = route.count < limit ? route.count : limit;
    for (size_t i = 0; i < n; ++i) w->route[n-1-i] = route.hops[i];
    w->remaining = (int)n;
    w->more_hops = n < route.count;
}

// Keep the opening trio near their introductions until the town grows.
static bool wider_town(const Game *g)
{
    return day_expansions(&g->day) > 0 || day_population(&g->day) > 3;
}

static bool can_explore(const Game *g, int who)
{
    // Let Plankton come back into range when his next encounter is due.
    return wider_town(g) && !(who == PLANKTON && g->encounters.rivals.retry == 1);
}

// Follow a moving leader, or let an oncoming walker finish a pass already
// underway. Don't queue behind someone paused by an interaction.
static bool following(const Game *g, int who, Cell next, int i)
{
    const Walker *w = &g->walkers[i];
    if (!w->remaining || w->rest || reacting(g,i) || bot_performance_frame(g,i) >= 0 ||
        (g->focus_who == i && g->focus_left > 0)) return false;
    if (w->passing && !g->walkers[who].passing) return true;
    Cell here = g->walkers[who].cell;
    int dx = next.x-here.x, dy = next.y-here.y;
    Cell dest = w->route[w->remaining-1];
    return w->cell.x == next.x+dx && w->cell.y == next.y+dy &&
           dest.x == w->cell.x+dx && dest.y == w->cell.y+dy;
}

// Keep the street destination and splice in a short shoulder pass. Search
// only the immediate neighborhood, never an unrelated road or a shortcut
// across a parcel. Each hop is rechecked when it is actually taken.
static bool pass_neighbor(Game *g, int who, bool patrol)
{
    enum { RADIUS = WALK_RANGE, WIDTH = 2*RADIUS+1, LOOK_AHEAD = WALK_RANGE };
    typedef struct { Cell cell; int parent, steps; } Stop;
    Stop queue[WIDTH*WIDTH];
    bool seen[WIDTH][WIDTH] = {0};
    Walker *w = &g->walkers[who];
    Cell start = w->cell;
    Cell home = g->neighbors[who];
    bool free_walk = !patrol && w->phase == STROLL && !roaming(g,who);
    bool local = free_walk && !wider_town(g);
    queue[0] = (Stop){.cell = start};
    seen[RADIUS][RADIUS] = true;
    int count = 1;
    for (int i = 0; i < count; ++i) {
        Stop from = queue[i];
        for (int j = 0; j < 4; ++j) {
            Cell dir = dirs[(j+who)%4];
            Cell c = {from.cell.x+dir.x,from.cell.y+dir.y};
            if (local && abs(c.x-home.x)+abs(c.y-home.y) > WALK_RANGE) continue;
            int x = c.x-start.x+RADIUS, y = c.y-start.y+RADIUS;
            if (x < 0 || y < 0 || x >= WIDTH || y >= WIDTH || seen[y][x] ||
                !walkable(g,c) ||
                (free_walk && clearing(&g->day,c)) ||
                blocker(g,who,from.cell,c,patrol || w->phase == RETURN_HOME) >= 0) continue;
            seen[y][x] = true;
            int at = count++;
            queue[at] = (Stop){c,i,from.steps+1};
            for (int n = 1; n <= LOOK_AHEAD && n <= w->remaining; ++n) {
                Cell rejoin = w->route[w->remaining-n];
                if (c.x != rejoin.x || c.y != rejoin.y) continue;
                if (w->remaining-n+queue[at].steps > TOWN_SIZE*TOWN_SIZE) return false;
                w->remaining -= n;
                w->passing = queue[at].steps;
                for (; at; at = queue[at].parent) w->route[w->remaining++] = queue[at].cell;
                return true;
            }
        }
    }
    return false;
}

// A rear approach is intentionally behind its own building. Other buildings
// still count as obstructions when choosing a landing or activity mark.
static bool obscured(const Town *town, Vector2 p, int ignore)
{
    for (int i = 0; i < town->count; ++i) {
        Object o = town->objects[i];
        if (o.kind == ignore) continue;
        Footprint f = town_footprint(town,footprints,i);
        Vector2 q = project(o.x+(f.w-1)*.5f, o.y+(f.h-1)*.5f);
        if (q.y >= p.y && q.y-p.y < (o.kind == GARDEN ? 30 : 170) &&
            fabsf(q.x-p.x) < catalog[o.kind].width*.5f+20) return true;
    }
    return false;
}

bool walk_obscured(const Town *town, Vector2 p)
{
    return obscured(town,p,-1);
}

// Choose just the first hop toward the closest reachable point. Search past
// the normal stroll radius: the partner may be several parcels away. Exclude
// the starting cell so a missed approach turns into a sidestep, not a wait.
// The floating target (-1) ignores people but prefers visible sand.
static Cell pursuit(const Game *g, int who, Cell start, Vector2 aim)
{
    typedef struct { Cell cell, first; } Stop;
    Stop queue[TOWN_SIZE*TOWN_SIZE];
    bool seen[TOWN_SIZE*TOWN_SIZE] = {0};
    Cell origin = window_origin(g,start);
    int initial = window_index(origin,start);
    if (initial < 0) return start;
    queue[0] = (Stop){start,start};
    seen[initial] = true;
    int count = 1;
    // At a dead end, walkers with fixed marks transfer rather than pacing back
    // and forth. A chase still needs the sidestep for a moving target.
    float dx0 = start.x-aim.x, dy0 = start.y-aim.y;
    bool rival = (who == KRABS || who == PLANKTON) && g->encounters.rivals.phase;
    bool fixed = rival || (partner(who) && day_sparring(&g->day)) || (who == PATRICK && g->day.builder);
    float best = fixed ? dx0*dx0+dy0*dy0 : INFINITY;
    Cell result = start;
    for (int i = 0; i < count; ++i) {
        Cell from = queue[i].cell;
        for (int j = 0; j < 4; ++j) {
            Cell c = {from.x+dirs[j].x,from.y+dirs[j].y};
            int slot = window_index(origin,c);
            if (slot < 0 || seen[slot] || !walkable(g,c) ||
                (rival && (day_clearing(&g->day,c,0) >= 0 || day_clearing(&g->day,c,1) >= 0)) ||
                (who >= 0 && blocker(g,who,from,c,rival) >= 0)) continue;
            seen[slot] = true;
            Cell first = i ? queue[i].first : c;
            queue[count++] = (Stop){c,first};
            float dx = c.x-aim.x, dy = c.y-aim.y;
            float cost = dx*dx + dy*dy;
            if (who >= 0 && fabsf(dx) <= .5f && fabsf(dy) <= .5f) return first;
            if (who < 0) {
                if (paved(g,c)) cost += 2;
                if (walk_obscured(&g->town,project(c.x,c.y))) cost += 4;
            }
            if (cost < best) {
                best = cost;
                result = first;
            }
        }
    }
    return result;
}

enum { FLOAT_HOP = 22 };

static int leader(int trip)
{
    return trip == 0 ? SPONGEBOB : PATRICK;
}

Vector2 fishing_target(const Game *g, int trip)
{
    if (trip < 0 || trip >= TRIP_COUNT) return (Vector2){0};
    const Walker *w = &g->walkers[leader(trip)];
    const FishingTrail *trail = &w->trail;
    if (!trail->ticks) return w->position;
    float t = (float)((trail->ticks-1)%FLOAT_HOP+1)/FLOAT_HOP;
    t = t*t*(3-2*t);
    return (Vector2){trail->from.x+t*(trail->to.x-trail->from.x),
                     trail->from.y+t*(trail->to.y-trail->from.y)};
}

static void drift(Game *g, int trip)
{
    Walker *w = &g->walkers[leader(trip)];
    FishingTrail *trail = &w->trail;
    if (g->day.trips[trip].ticks <= 0 || g->day.trips[trip].fields) {
        trail->ticks = 0;
        return;
    }
    if (!trail->ticks) {
        trail->origin = trail->to = w->elapsed ? w->route[w->remaining-1] : w->cell;
        trail->from = w->position;
    }
    if (trail->ticks % FLOAT_HOP == 0 && (trail->ticks || !w->elapsed)) {
        // A looping lure, with a different starting direction for each solo.
        float angle = trail->ticks * (2*PI/(18*FLOAT_HOP)) + trip*PI;
        Vector2 aim = {trail->origin.x+3*cosf(angle),trail->origin.y+2.5f*sinf(angle)};
        trail->from = (Vector2){trail->to.x,trail->to.y};
        trail->to = pursuit(g,-1,trail->to,aim);
    }
    ++trail->ticks;
}

static void chase(Game *g, int who, int trip)
{
    Walker *w = &g->walkers[who];
    Vector2 aim = fishing_target(g,trip);
    if (g->day.trips[trip].members != (1 << who)) {
        // Reach from opposite sides of the bell in projected space.
        float flank = who == SPONGEBOB ? -.6f : .6f;
        aim.x += flank;
        aim.y -= flank;
    }
    Cell next = pursuit(g,who,w->cell,aim);
    if (next.x == w->cell.x && next.y == w->cell.y) {
        w->rest = SIM_HZ/5;
        return;
    }
    w->route[0] = next;
    w->remaining = 1;
    w->duration = who == SPONGEBOB ? 13 : 15;
}

static bool outside_stroll(const Game *g, int who)
{
    Cell home = g->neighbors[who], c = g->walkers[who].cell;
    return abs(c.x-home.x)+abs(c.y-home.y) > WALK_RANGE;
}

// Pace along the door-facing edge of the 2x2 Bucket. The extra strip
// around it lets Plankton round a corner or use the other side at a map edge.
static Cell shop_local(Destination shop, Cell c)
{
    int x = c.x-shop.house.x, y = c.y-shop.house.y;
    if (shop.facing & 2) {
        x = 1-x;
        y = 1-y;
    }
    return shop.facing & 1 ? (Cell){y,x} : (Cell){x,y};
}

static bool near_shop(Destination shop, Cell c)
{
    Cell p = shop_local(shop,c);
    return p.x >= -1 && p.x <= 3 && p.y >= -1 && p.y <= 3;
}

static int parade_cost(const Town *town, Destination shop, Cell c)
{
    Cell p = shop_local(shop,c);
    bool behind = obscured(town,project(c.x,c.y),shop.facing & 2 ? CHUM_BUCKET : -1);
    return abs(p.x-2) + (p.y < 0 ? 4 : 0) + (behind ? 10 : 0);
}

// Pick a stretch of street ahead of Patrick, not his occupied tile. The
// second officer can see the first one's route when choosing a parallel walk.
static Cell ahead(const Walker *w)
{
    return w->remaining ? w->route[w->remaining > 3 ? w->remaining-3 : 0] : w->cell;
}

static bool patrolling(const Game *g, int who)
{
    return (is_officer(who) || who == PATRICK) && g->mode == STORY && !g->police_cooldown &&
           g->tool == BROWSE && g->panel == NO_PANEL && (!g->pressed || g->panning) && g->drag_food < 0 &&
           !g->police_near && !g->day.builder && day_trip(&g->day,PATRICK) < 0 &&
           stroll_free(g,PATRICK) && stroll_free(g,OFFICER_TALL) && stroll_free(g,OFFICER_SHORT);
}

static double patrol_cost(Cell c, Cell aim, Cell partner, bool road, bool behind)
{
    double x = (double)c.x-aim.x, y = (double)c.y-aim.y;
    double dx = (double)c.x-partner.x, dy = (double)c.y-partner.y;
    return 6*(x*x+y*y) + dx*dx+dy*dy + (road ? 0 : 12) + (behind ? 10 : 0);
}

// Bounded breadth-first search. Sample reachable destinations by weight,
// preferring walks along the main streets and out from behind tall scenery.
static bool plan_route(const Game *g, int who, const Destination *station, Walker *w)
{
    typedef struct { Cell cell; int parent, steps, roads, obscured; } Stop;
    Stop queue[TOWN_SIZE*TOWN_SIZE];
    int seen[TOWN_SIZE*TOWN_SIZE] = {0}; // One-based queue indices.
    Cell origin = window_origin(g,w->cell);
    int initial = window_index(origin,w->cell);
    if (initial < 0) return false;
    Cell home = g->neighbors[who];
    bool lagoon = station && station->house.kind == GOO_SIGN;
    bool retreat = station && station->house.kind == MOAI;
    bool door_edge = retreat || (station && station->house.kind == JAIL);
    // A local traffic detour must honor the same visible edges as the city route.
    bool front = station && !(station->facing & 2) &&
                 ((expanded(g) && station->house.kind != CHUM_BUCKET) ||
                  station->house.kind == CINEMA || station->house.kind == ROCKET ||
                  station->house.kind == KRUSTY_KRAB);
    bool patrol = !station && patrolling(g,who);
    bool touring = station || patrol || roaming(g,who);
    bool explore = !touring && can_explore(g,who);
    bool across = explore && roll(w,3) == 0;
    Cell aim = {0}, buddy = {0};
    Vector2 sill = {0};
    if (lagoon) {
        aim = (Cell){station->house.x,station->house.y};
    } else if (station) {
        sill = door(*station);
        aim = (Cell){(int)roundf(sill.x),(int)roundf(sill.y)};
        if (!expanded(g)) sill = (Vector2){aim.x,aim.y};
    } else if (patrol) {
        const Walker *patrick = &g->walkers[PATRICK];
        aim = encounter_napping(g,PATRICK) ? patrick->cell : ahead(patrick);
        buddy = ahead(&g->walkers[who == OFFICER_TALL ? OFFICER_SHORT : OFFICER_TALL]);
        if (who == PATRICK) aim = ahead(&g->walkers[OFFICER_SHORT]);
    }
    bool marching = !station && touring && who == PLANKTON;
    Destination shop = {0};
    double best = INFINITY;
    if (marching) {
        shop = destination(g,who);
        if (!near_shop(shop,w->cell)) return false;
    }
    if (!touring && !explore && outside_stroll(g,who)) {
        Cell next = pursuit(g,who,w->cell,(Vector2){home.x,home.y});
        if (next.x != w->cell.x || next.y != w->cell.y) w->route[w->remaining++] = next;
        w->duration = (int)(pace[who].stroll_seconds*SIM_HZ);
        return true;
    }
    queue[0] = (Stop){.cell = w->cell};
    seen[initial] = 1;
    int count = 1, goal = 0, first = roll(w,4);
    unsigned total = 0, distant = 0;
    for (int i = 0; i < count; ++i) {
        Stop from = queue[i];
        if (!patrol && !station && !across && from.steps == (marching ? 4 : WALK_RANGE)) continue;
        // Score the stair before exploring neighbors: a resident already on
        // the step can enter without first walking away from the building.
        if (lagoon) {
            // Finish this BFS layer to choose the most paved equal-length walk.
            if (best < INFINITY && from.steps > queue[goal].steps) break;
            if (abs(from.cell.x-aim.x)+abs(from.cell.y-aim.y) == 1 &&
                clear_mark(g,who,from.cell) &&
                from.steps-from.roads < best) {
                best = from.steps-from.roads;
                goal = i;
            }
            if (best < INFINITY) continue;
        } else if (station && at_entrance(from.cell,*station) &&
                   (!front || (from.cell.x >= station->house.x && from.cell.y >= station->house.y)) &&
                   (!door_edge || (station->facing & 1 ? from.cell.y == aim.y : from.cell.x == aim.x))) {
            if (retreat) {
                goal = i;
                best = 0;
                break;
            }
            double dx = from.cell.x-sill.x, dy = from.cell.y-sill.y;
            double cost = 10*(dx*dx+dy*dy) + from.steps - from.roads;
            if (cost < best) {
                best = cost;
                goal = i;
            }
        }
        if (retreat && from.steps >= 12) continue;
        for (int j = 0; j < 4; ++j) {
            Cell dir = dirs[(j+first)%4];
            Cell c = {from.cell.x+dir.x, from.cell.y+dir.y};
            int slot = window_index(origin,c);
            if (slot < 0 || (!touring && !explore &&
                abs(c.x-home.x)+abs(c.y-home.y) > WALK_RANGE)) continue;
            int reached = seen[slot];
            if (reached) {
                // BFS finishes the previous layer before expanding this tile.
                // Among equally short routes, carry the most pavement forward.
                Stop *old = &queue[reached-1];
                if ((across || lagoon) && old->steps == from.steps+1 && from.roads > queue[old->parent].roads &&
                    clear_hop(g,who,from.cell,c)) {
                    old->roads += from.roads-queue[old->parent].roads;
                    old->obscured += from.obscured-queue[old->parent].obscured;
                    old->parent = i;
                }
                continue;
            }
            if (!walkable(g,c) || (marching && !near_shop(shop,c)) ||
                ((marching || lagoon || door_edge || !touring) && clearing(&g->day,c))) continue;
            if (blocker(g,who,from.cell,c,patrol || (station && !lagoon)) >= 0) continue;
            seen[slot] = count+1;
            Vector2 p = project(c.x,c.y);
            // Strollers walk past the doorman, but don't stop right in front of him.
            bool crowded = !station && g->walkers[REG].lifting && !clear_hop(g,who,c,c);
            bool road = paved(g,c), behind = !station && !marching && walk_obscured(&g->town,p);
            Stop next = {c,i,from.steps+1,from.roads+road,from.obscured+behind};
            queue[count] = next;
            if (across && next.steps > WALK_RANGE) {
                // Sample distant places separately so a busy central street
                // cannot outweigh every street end or open parcel across town.
                if (!crowded && abs(c.x-w->cell.x)+abs(c.y-w->cell.y) >= WALK_RANGE+DAY_EDGE/2) {
                    unsigned weight = (road ? 8 : 1) * (behind ? 1 : 5);
                    distant += weight;
                    if (roll(w,distant) < weight) goal = count;
                }
                ++count;
                continue;
            }
            if (station) {
                ++count;
                continue;
            }
            if (marching || patrol) {
                // BFS visits equal-cost marks nearest first. Keep the last
                // one so he walks the length of the lane before reversing.
                double cost = patrol ? patrol_cost(c,aim,buddy,road,behind) + (next.steps < 3 ? 36 : 0)
                                     : parade_cost(&g->town,shop,c);
                if (cost <= best) {
                    best = cost;
                    goal = count;
                }
                ++count;
                continue;
            }
            if (crowded) {
                ++count;
                continue;
            }
            unsigned weight = (road ? 16 : 1) * (1 + 4*next.roads/next.steps);
            if (next.steps >= 3) weight *= 5;
            if (!behind) weight *= 6;
            if (!next.obscured) weight *= 4;
            if (!explore && fabsf(p.x) <= 310 && fabsf(p.y-560) <= 135) weight *= 5;
            if (next.roads == next.steps) weight *= 4;
            total += weight;
            if (roll(w,total) < weight) goal = count;
            ++count;
        }
    }
    if (station) {
        if (best == INFINITY) return false;
        w->remaining = w->passing = 0;
        w->more_hops = false;
        w->teleport = false;
        w->duration = pace[who].return_ticks;
    }
    // Reassess the moving target every few hops, using normal traffic checks.
    while (patrol && queue[goal].steps > 6) goal = queue[goal].parent;
    for (; goal; goal = queue[goal].parent) w->route[w->remaining++] = queue[goal].cell;
    if (!station || lagoon) w->duration = (int)(pace[who].stroll_seconds*SIM_HZ) + (int)roll(w,5);
    return true;
}

static bool plan(Game *g, int who, const Destination *station)
{
    Walker *w = &g->walkers[who];
    if (!station && who == PLANKTON && roaming(g,who) && !near_shop(destination(g,who),w->cell))
        stage_parade(g);
    return plan_route(g,who,station,w);
}

// Plan from a planted foot. A successful empty route means already beside the sign.
static bool plan_lagoon(Game *g, int who)
{
    Cell sign = g->day.lots[LAGOON_LOT];
    int index = town_at(&g->town,footprints,sign);
    if (index < 0 || g->town.objects[index].kind != GOO_SIGN) return false;
    Destination target = {g->town.objects[index],0};
    Walker *w = &g->walkers[who];
    if (expanded(g)) {
        CityRoute route = trip_route(g,w->cell,target.house);
        if (route.status == CITY_ROUTE_ENTRANCE) copy_leg(w,route);
        city_route_free(&route);
        if (w->remaining && (clear_hop(g,who,w->cell,w->route[w->remaining-1]) ||
                             pass_neighbor(g,who,false))) {
            w->duration = (int)(pace[who].stroll_seconds*SIM_HZ) + (int)roll(w,5);
            return true;
        }
        // A neighbor may be using the step. Look for another local entrance.
        w->remaining = 0;
    }
    return plan(g,who,&target);
}

static Destination destination(const Game *g, int who)
{
    int index = 0, kind = KRUSTY_KRAB;
    Cell origin = g->day.opening[0];
    const Walker *w = &g->walkers[who];
    // Keep an alternate door through the exit, even after an early claim.
    int venue = w->venue;
    if (!venue && day_job(&g->day,who).phase == WORK_GOING && w->phase != EXIT_HOUSE)
        venue = work_venue(&g->day,who);
    if (who != KRABS && venue != -1) {
        int lot = venue ? venue-1 :
                  outing_busy(&g->day,who) ? outing_defs[g->day.outing.kind].lot : day_home_lot(who);
        if (lot < 0) return (Destination){{-1,-1,-1},0};
        index = day_lot_index(&g->day,lot);
        kind = lot_kinds[lot];
        origin = g->day.lots[lot];
    }
    int facing = index >= 0 && index < g->town.count &&
                 g->town.objects[index].kind == kind ? g->town.flipped[index] : 0;
    return (Destination){{kind,origin.x,origin.y},facing};
}

// Convert a threshold in the supplied building frame to fractional grid cells.
static Vector2 threshold(int kind, int width, int height, int x, int y)
{
    Footprint f = footprints[kind];
    float scale = (float)catalog[kind].width/width;
    float dx = (x-width*.5f)*scale/64;
    float dy = (y-height*catalog[kind].anchor)*scale/32;
    return (Vector2){(f.w-1)*.5f+dy+dx,(f.h-1)*.5f+dy-dx};
}

static Vector2 door_offset(int kind)
{
    // Doors face the front of the projected sprite, not its back corner.
    switch (kind) {
    case KRUSTY_KRAB: return threshold(kind,682,546,451,434);
    case GYM: return threshold(kind,566,462,392,396);
    case PUFF_HOME: return threshold(kind,450,416,214,295); // Under the striped awning.
    case CINEMA: return threshold(kind,450,484,310,394);
    case ROCKET: return threshold(kind,321,594,167,464); // Board via the deck below the raised hatch.
    case MUSEUM: return threshold(kind,670,756,476,647); // Top of the entrance ramp.
    case CHUM_BUCKET: return threshold(kind,280,502,200,469);
    case WORKSHOP: return threshold(kind,338,393,262,347);
    case POLICE_STATION: return threshold(kind,446,438,354,374); // Top stair below the double doors.
    case JAIL: return threshold(kind,654,574,580,532); // Sill of the small entrance on the right.
    case KELPSHAKE: return threshold(kind,400,688,307,642);
    case TREEDOME: return threshold(kind,592,494,557,478);
    case JUDY_HOME: return threshold(kind,202,462,120,410); // Top stair, like Dave's 2×1 home.
    case HARRY_HOME: return threshold(kind,231,496,122,474);
    case FRANK_HOME: return threshold(kind,300,458,204,394);
    case MARTHA_HOME: return threshold(kind,202,462,120,410);
    case TOMMY_HOME: return threshold(kind,311,530,238,491);
    case BILL_HOME: return threshold(kind,300,458,204,394);
    case JELLY_STAND: return threshold(kind,578,438,419,360); // The opening under the banner.
    case SALTY_SPITOON: return threshold(kind,316,490,186,461);
    case TOWER_HOME: return threshold(kind,308,1246,232,1220);
    case JOHN_HOME: return threshold(kind,245,399,172,363);
    case SUSIE_HOME: return threshold(kind,243,399,171,364);
    case TYLER_HOME: return threshold(kind,231,496,122,474);
    case SOPHIE_HOME: return threshold(kind,300,458,204,394);
    case LENNY_HOME: return threshold(kind,243,399,171,363);
    case BOB_HOME: return threshold(kind,309,528,237,490);
    case CIVILIAN_HOME: return threshold(kind,245,401,172,365);
    case CIVILIAN_TOWER: return threshold(kind,202,462,119,404);
    case CIVILIAN_BEND: return threshold(kind,231,496,122,474);
    case CIVILIAN_TERRACE: return threshold(kind,309,530,237,491);
    case CIVILIAN_PIER: return threshold(kind,300,458,204,394);
    case ANCHOR_HOME: return threshold(kind,566,640,315,560);
    case PINEAPPLE: return (Vector2){1.47f,.69f};
    // The blue house has a shallow 2x1 footprint. Aim at the top stair.
    case DAVE_HOME: return (Vector2){.8f,.04f};
    case MOAI: return (Vector2){1.55f,.5f};
    // Patrick slips under the front lip of the rock.
    case ROCK_HOME: return (Vector2){1.15f,1.15f};
    default: return (Vector2){0};
    }
}

Vector2 building_door(Object house, int facing)
{
    // Swapping local axes swaps the footprint center and reflects projected X.
    Vector2 offset = door_offset(house.kind);
    if (facing & 1) offset = (Vector2){offset.y,offset.x};
    if (facing & 2) {
        Footprint f = oriented(footprints[house.kind],facing);
        offset = (Vector2){f.w-1-offset.x,f.h-1-offset.y};
    }
    return (Vector2){house.x+offset.x,house.y+offset.y};
}

static Vector2 door(Destination target)
{
    return building_door(target.house,target.facing);
}

static bool city_commute(Game *g, int who, Destination target)
{
    Walker *w = &g->walkers[who];
    CityRoute route = trip_route(g,w->cell,target.house);
    bool transfer = route.status == CITY_ROUTE_TRANSFER;
    Cell end = route.count ? route.hops[route.count-1] : w->cell;
    bool reachable = route.status == CITY_ROUTE_ENTRANCE ||
                     (transfer && (who != PLANKTON || beside(end,target)));
    if (reachable) {
        copy_leg(w,route);
        w->duration = pace[who].return_ticks;
        w->phase = RETURN_HOME;
        w->teleport = !w->more_hops && transfer && who != PLANKTON;
        if (!transfer && who != PLANKTON) {
            // A legal front edge can still be several tiles from the sill.
            // Walk around the corner before starting the short entry pose.
            Vector2 sill = door(target);
            bool far = !(target.facing & 2) && (fabsf(end.x-sill.x) > 1 || fabsf(end.y-sill.y) > 1);
            bool stair = use_door_route(&g->day,who);
            if (far || stair) {
                if (w->remaining) w->more_hops = true;
                else if (!plan(g,who,&target) && stair) w->teleport = true;
            }
        }
    }
    city_route_free(&route);
    return reachable;
}

static bool taken(const Game *g, Cell c)
{
    return expanded(g) ? city_at(g->city,c) || city_obstacle(g->city,c) :
                         town_at(&g->town,footprints,c) >= 0;
}

// Does anything stand between this cell and the building?
static bool in_sight(const Game *g, Cell c, Cell house, Footprint f)
{
    float x = house.x+(f.w-1)*.5f-c.x, y = house.y+(f.h-1)*.5f-c.y;
    int steps = 2*(int)ceilf(fmaxf(fabsf(x),fabsf(y)));
    for (int i = 1; i < steps; ++i) {
        Cell at = {c.x+(int)roundf(x*i/steps),c.y+(int)roundf(y*i/steps)};
        if (at.x >= house.x && at.y >= house.y && at.x < house.x+f.w && at.y < house.y+f.h) break;
        if (taken(g,at)) return false;
    }
    return true;
}

// The critic looks at the original restaurant from the side, far enough away that
// his clipboard doesn't cover it. Distances are in pixels from its middle.
static float spot_cost(const Game *g, Cell c)
{
    Destination target = destination(g,KRABS);
    Footprint f = oriented(footprints[KRUSTY_KRAB],target.facing);
    Vector2 middle = {target.house.x+(f.w-1)*.5f,target.house.y+(f.h-1)*.5f};
    Vector2 p = project(c.x-middle.x,c.y-middle.y);
    float dx = fabsf(p.x)-160, dy = p.y-88;
    if (fabsf(dx) > 80 || fabsf(dy) > 56 || !walkable(g,c) || clearing(&g->day,c)) return INFINITY;
    float cost = (dx < 0 ? 6 : 1)*dx*dx+dy*dy; // Any closer and he'd cover the Enter sign.
    if ((p.x < 0) != (target.facing & 1)) cost += 4000; // Away from that sign.
    if (paved(g,c)) cost += 300;
    if (!in_sight(g,c,(Cell){target.house.x,target.house.y},f)) cost += 6000;
    // The rows in front of him, 16 pixels apart. The closer something stands, the
    // more it hides. From the fifth on that's his feet at most.
    static const int hidden[] = {0,15000,12500,10000,7500,1200,500};
    for (int row = 1; row <= 6; ++row) {
        int a = row/2, b = row-a;
        if (!taken(g,(Cell){c.x+a,c.y+b}) && !taken(g,(Cell){c.x+b,c.y+a})) continue;
        cost += hidden[row];
        break;
    }
    return cost;
}

static void face_restaurant(Game *g)
{
    Walker *w = &g->walkers[GENE];
    Destination target = destination(g,KRABS);
    Footprint f = oriented(footprints[KRUSTY_KRAB],target.facing);
    w->left = w->cell.x-w->cell.y > target.house.x-target.house.y+(f.w-f.h)*.5f;
    w->uphill = false;
}

typedef struct { Cell cell; int parent, steps; } Stop;

// The cost of the best spot within reach. The queue holds the way there.
static float find_spot(const Game *g, bool traffic, Stop *queue, int *goal)
{
    const Walker *w = &g->walkers[GENE];
    Cell origin = window_origin(g,w->cell);
    int initial = window_index(origin,w->cell);
    if (initial < 0 || window_index(origin,g->day.opening[0]) < 0) return INFINITY;
    bool seen[TOWN_SIZE*TOWN_SIZE] = {0};
    seen[initial] = true;
    queue[0] = (Stop){.cell=w->cell};
    float best = INFINITY;
    for (int i = 0, count = 1; i < count; ++i) {
        Stop from = queue[i];
        float cost = spot_cost(g,from.cell)+from.steps;
        if (cost < best && (!traffic || clear_hop(g,GENE,from.cell,from.cell))) {
            best = cost;
            *goal = i;
        }
        for (int j = 0; j < 4; ++j) {
            Cell c = {from.cell.x+dirs[j].x,from.cell.y+dirs[j].y};
            int slot = window_index(origin,c);
            if (slot < 0 || seen[slot] || !walkable(g,c) || clearing(&g->day,c) ||
                (traffic && blocker(g,GENE,from.cell,c,true) >= 0)) continue;
            seen[slot] = true;
            queue[count++] = (Stop){c,i,from.steps+1};
        }
    }
    return best;
}

// Walk straight to the best spot. Passers-by move on, so he sets off for it even
// if they're in the way, and settles for a worse one the longer they hold him up.
static bool plan_spot(Game *g)
{
    Stop around[TOWN_SIZE*TOWN_SIZE], through[TOWN_SIZE*TOWN_SIZE];
    Walker *w = &g->walkers[GENE];
    int goal = 0, straight = 0;
    float clear = find_spot(g,true,around,&goal), best = find_spot(g,false,through,&straight);
    if (best == INFINITY) return false;
    const Stop *way = around;
    if (clear > best+1000+20*g->day.critic.ticks) {
        way = through;
        goal = straight;
    }
    w->remaining = w->passing = 0;
    w->more_hops = w->teleport = false;
    for (; goal; goal = way[goal].parent) w->route[w->remaining++] = way[goal].cell;
    w->duration = pace[GENE].return_ticks;
    w->phase = RETURN_HOME;
    return true;
}

// From far away he takes the usual way to the door. Interrupt it close to the
// restaurant, where a local search finds his spot.
static void shorten(Walker *w, Object house)
{
    for (int n = WALK_RANGE; n < w->remaining; ++n) {
        Cell c = w->route[w->remaining-n];
        if (abs(c.x-house.x) > WALK_RANGE || abs(c.y-house.y) > WALK_RANGE) continue;
        memmove(w->route,w->route+w->remaining-n,n*sizeof *w->route);
        w->remaining = n;
        w->more_hops = true;
        w->teleport = false;
        return;
    }
}

// After loading he's in front of the restaurant again. Without a free spot
// there he heads for the door, so that time away still counts.
static void stage_critic(Game *g)
{
    int phase = g->day.critic.phase;
    if (phase != CRITIC_LOOKING && phase != CRITIC_ENTERING) return;
    Walker *w = &g->walkers[GENE];
    Cell house = g->day.opening[0];
    float best = INFINITY;
    for (int y = -WALK_RANGE; y <= 2*WALK_RANGE; ++y)
        for (int x = -WALK_RANGE; x <= 2*WALK_RANGE; ++x) {
            Cell c = {house.x+x,house.y+y};
            float cost = spot_cost(g,c);
            if (cost >= best || !clear_hop(g,GENE,c,c)) continue;
            best = cost;
            w->cell = c;
        }
    if (best == INFINITY) {
        day_critic_skip_look(&g->day);
        return;
    }
    w->position = (Vector2){w->cell.x,w->cell.y};
    face_restaurant(g);
}

static bool begin_inspection(Game *g, int who)
{
    Walker *w = &g->walkers[who];
    if (who != GENE || g->day.critic.phase != CRITIC_GOING || spot_cost(g,w->cell) == INFINITY ||
        !day_critic_arrive(&g->day)) return false;
    w->phase = STROLL;
    w->teleport = false;
    face_restaurant(g);
    g->dirty = true;
    return true;
}

static void commute(Game *g, int who)
{
    Walker *w = &g->walkers[who];
    Destination target = destination(g,who);
    Object house = target.house;
    bool inspecting = who == GENE && g->day.critic.phase == CRITIC_GOING;
    // Note the door already. Time away can finish the job before he gets there.
    if (who == GENE && g->day.critic.phase == CRITIC_ENTERING) w->venue = -1;
    w->remaining = w->passing = w->rest = 0;
    w->more_hops = false;
    // Without a free spot in front of the restaurant he goes straight in.
    if (inspecting && plan_spot(g)) return;
    // Two original parcels may connect only through the outer streets.
    if (expanded(g)) {
        if (!city_commute(g,who,target)) {
            w->phase = STROLL;
            w->rest = SIM_HZ/2;
        } else if (inspecting) shorten(w,house);
        return;
    }
    if (use_door_route(&g->day,who)) {
        // Route to the stair around the other walkers' current hops.
        // Keep the standard street transfer as a fallback for sealed lots.
        w->phase = RETURN_HOME;
        if (plan(g,who,&target)) return;
    }
    int n = street_route(&g->day,&g->town,w->cell,house,w->route);
    if (who == PLANKTON && n >= 0) {
        // An outdoor parade has no door transfer. Try open ground if the
        // road stops short or only reaches the wrong side of a rear shop.
        Cell end = n ? w->route[n-1] : w->cell;
        if (paved(g,end) && !street_at_entrance(end,house,target.facing) &&
            (!n || street_at_door_facing(end,house,target.facing))) {
            Town sand = g->town;
            memset(sand.paths,0,sizeof sand.paths);
            n = street_route(&g->day,&sand,w->cell,house,w->route);
            if (!n && !street_at_door_facing(w->cell,house,target.facing)) n = -1;
        }
    }
    // A disconnected street end is a legal transfer. A walker trapped on
    // sand without a reachable street or doorstep must retry instead.
    if (n < 0 || (!n && !street_at_door_facing(w->cell,house,target.facing) &&
                  !paved(g,w->cell))) {
        w->phase = STROLL;
        w->rest = SIM_HZ/2;
        return;
    }
    // The pathfinder returns travel order; the walker pops a stack.
    for (int i = 0; i < n/2; ++i) {
        Cell c = w->route[i];
        w->route[i] = w->route[n-1-i];
        w->route[n-1-i] = c;
    }
    w->remaining = n;
    w->duration = pace[who].return_ticks;
    w->phase = RETURN_HOME;
    Cell end = n > 0 ? w->route[0] : w->cell;
    bool rear = target.facing & 2;
    // Man Ray and Kevin only reach this fallback when the entrance edge is
    // sealed. A transfer keeps them from cutting across a 4x4 lot.
    w->teleport = who != PLANKTON && (who == MAN_RAY || who == KEVIN ||
                  !street_at_entrance(end,house,target.facing) ||
                  (!rear && (end.x < house.x || end.y < house.y)) ||
                  obscured(&g->town,project(end.x,end.y),rear ? house.kind : -1));
}

static Cell exit_cell(Game *g, int who)
{
    Destination target = destination(g,who);
    Vector2 entrance = door(target);
    bool rear = target.facing & 2;
    // The usual standing spot may have been taken during the trip. Find
    // the closest clear spot, favoring a street in front of the building.
    Cell result = g->neighbors[who];
    float best = INFINITY;
    Cell origin = window_origin(g,(Cell){target.house.x,target.house.y});
    for (int row = 0; row < TOWN_SIZE; ++row) {
        for (int column = 0; column < TOWN_SIZE; ++column) {
            int x = origin.x+column, y = origin.y+row;
            Cell c = {x,y};
            if (!walkable(g,c) || !clear_hop(g,who,c,c)) continue;
            float cost = hypotf(x-entrance.x,y-entrance.y);
            if (!paved(g,c)) cost += .6f;
            if (!rear && (target.house.kind == ROCKET || target.house.kind == CINEMA) &&
                (x < target.house.x || y < target.house.y)) cost += 4;
            if (rear && !at_entrance(c,target)) cost += 2;
            if (target.house.kind == JELLY_STAND && !open_side(c,target)) cost += 4;
            if (obscured(&g->town,project(x,y),rear ? target.house.kind : -1)) cost += 2;
            if (cost < best) {
                best = cost;
                result = c;
            }
        }
    }
    return result;
}

// Finish just the step underfoot, without a position jump.
static void interrupt(Walker *w, WalkPhase phase)
{
    if (w->elapsed) w->route[0] = w->route[w->remaining-1];
    w->remaining = w->elapsed ? 1 : 0;
    w->phase = phase;
    w->rest = w->passing = 0;
    w->more_hops = w->sign_route = false;
    w->teleport = false;
}

static bool clear_mark(const Game *g, int who, Cell c)
{
    return walkable(g,c) && !clearing(&g->day,c) && clear_hop(g,who,c,c);
}

// A place to stay for minutes. The visitors of a ride have only its doorstep.
static bool lasting_mark(const Game *g, int who, Cell c)
{
    return clear_mark(g,who,c) && !city_ride_gate(g->city,c,0);
}

// Keep a clear landing stable through the return animation. Only a completely
// surrounded sign needs a wider search; never fall back to the resident's home.
static void stage_lagoon(Game *g, int who)
{
    Walker *w = &g->walkers[who];
    Cell sign = g->day.lots[LAGOON_LOT], mark = w->cell;
    if (abs(mark.x-sign.x)+abs(mark.y-sign.y) != 1 || !clear_mark(g,who,mark)) {
        int best = INT_MAX;
        for (int j = 0; j < 4; ++j) {
            Cell c = {sign.x+dirs[j].x,sign.y+dirs[j].y};
            if (!clear_mark(g,who,c)) continue;
            int cost = 2*walk_obscured(&g->town,project(c.x,c.y)) + !paved(g,c);
            if (cost < best) {
                best = cost;
                mark = c;
            }
        }
        if (best == INT_MAX) {
            Cell origin = window_origin(g,sign);
            for (int row = 0; row < TOWN_SIZE; ++row)
                for (int column = 0; column < TOWN_SIZE; ++column) {
                    int x = origin.x+column, y = origin.y+row;
                    int distance = abs(x-sign.x)+abs(y-sign.y);
                    if (distance < best && clear_mark(g,who,(Cell){x,y})) {
                        best = distance;
                        mark = (Cell){x,y};
                    }
                }
        }
    }
    w->elapsed = 0;
    interrupt(w,STROLL);
    w->sign_wait = 0;
    w->cell = mark;
    w->position = (Vector2){mark.x,mark.y};
    w->left = mark.x-sign.x < mark.y-sign.y;
}

// Restore a running performance at the new storefront after a move or load.
static void stage_parade(Game *g)
{
    Walker *w = &g->walkers[PLANKTON];
    Destination shop = destination(g,PLANKTON);
    int best = INT_MAX;
    int dir = shop.facing & 2 ? -1 : 1;
    int base = shop.facing & 2 ? 1 : 0;
    for (int y = -1; y <= 3; ++y)
        for (int x = -1; x <= 3; ++x) {
            Cell c = {shop.house.x+base+dir*x,shop.house.y+base+dir*y};
            if (!clear_mark(g,PLANKTON,c)) continue;
            int cost = parade_cost(&g->town,shop,c);
            if (cost < best) {
                best = cost;
                w->cell = c;
            }
        }
    w->elapsed = 0;
    interrupt(w,STROLL);
    w->position = (Vector2){w->cell.x,w->cell.y};
}

// Reg leans on the wall beside the arch. From behind he waits in front of the
// chimney corner instead. Offsets from the first tile of the lot, by facing.
static void stand_guard(Game *g)
{
    static const Vector2 beside[4] = {{.45f,2}, {2,.45f}, {.25f,2.5f}, {2.5f,.25f}};
    Walker *w = &g->walkers[REG];
    Destination home = destination(g,REG);
    Vector2 at = beside[home.facing & 3];
    Cell c = {home.house.x+(int)roundf(at.x),home.house.y+(int)roundf(at.y)};
    // Patrick may already be hammering away next door, for minutes on end.
    const Walker *patrick = &g->walkers[PATRICK];
    Vector2 p = project(home.house.x+at.x,home.house.y+at.y);
    Vector2 q = project(patrick->build_mark.x,patrick->build_mark.y);
    bool room = !patrick->build_site || fabsf(p.x-q.x) >= 64 || fabsf(p.y-q.y) >= 96;
    for (int y = (int)floorf(at.y); y <= (int)ceilf(at.y); ++y)
        for (int x = (int)floorf(at.x); x <= (int)ceilf(at.x); ++x) {
            Cell near = {home.house.x+x,home.house.y+y};
            room = room && walkable(g,near) && !clearing(&g->day,near);
        }
    w->elapsed = 0;
    interrupt(w,STROLL);
    w->doorway = 0;
    w->lifting = true;
    w->uphill = false;
    w->cell = room ? c : exit_cell(g,REG);
    w->post = room ? (Vector2){home.house.x+at.x,home.house.y+at.y} : (Vector2){w->cell.x,w->cell.y};
    w->position = w->post;
    face_street(g,REG);
}

// Back onto the middle of his tile before he strolls on.
static void leave_guard(Game *g)
{
    Walker *w = &g->walkers[REG];
    float x = w->cell.x-w->position.x, y = w->cell.y-w->position.y;
    float left = hypotf(x,y), step = 1/(pace[REG].stroll_seconds*SIM_HZ);
    if (left > step) {
        w->position.x += x*step/left;
        w->position.y += y*step/left;
        w->left = x < y;
        w->uphill = x+y < 0;
        return;
    }
    w->position = (Vector2){w->cell.x,w->cell.y};
    w->lifting = false;
    w->rest = SIM_HZ/2;
}

// The two opposite corners of a grid square share a baseline, 64 px apart.
// Aim just beyond the Treedome's front edge; prefer a visible pair over
// nearer sand behind a building. Check both ends of other walkers' hops.
static bool spar_left(const Game *g, Cell *best)
{
    Destination dome = destination(g,SANDY);
    Footprint f = oriented(footprints[TREEDOME],dome.facing);
    bool rear = dome.facing & 2;
    // A half turn swaps the partners' marks. Keep Bob on screen left.
    Cell aim = {dome.house.x+(rear ? -1 : f.w-1),dome.house.y+(rear ? 0 : f.h)};
    int score = INT_MAX;
    Cell origin = window_origin(g,aim);
    for (int row = 1; row < TOWN_SIZE; ++row) {
        for (int column = 0; column+1 < TOWN_SIZE; ++column) {
            int x = origin.x+column, y = origin.y+row;
            Cell a = {x,y}, b = {x+1,y-1};
            int dx = x-aim.x, dy = y-aim.y;
            int cost = dx*dx+dy*dy;
            if (cost >= score || !lasting_mark(g,SPONGEBOB,a) || !lasting_mark(g,SANDY,b)) continue;
            if (obscured(&g->town,project(a.x,a.y),rear ? TREEDOME : -1)) cost += 100;
            if (obscured(&g->town,project(b.x,b.y),rear ? TREEDOME : -1)) cost += 100;
            if (cost < score) {
                score = cost;
                *best = a;
            }
        }
    }
    return score != INT_MAX;
}

bool spar_position(const Game *g, Vector2 *out)
{
    if (!g || !out || !day_built(&g->day,SANDY_LOT)) return false;
    const Walker *bob = &g->walkers[SPONGEBOB];
    Cell a;
    if (bob->spar_reserved && day_sparring(&g->day)) a = bob->spar_mark;
    else if (!spar_left(g,&a)) return false;
    *out = (Vector2){a.x+.5f,a.y-.5f};
    return true;
}

Vector2 spar_center(const Game *g)
{
    Vector2 center = {.5f,-.5f};
    spar_position(g,&center);
    return center;
}

static Cell travel_mark(const Walker *w)
{
    return w->build_site ? w->build_mark : w->spar_mark;
}

static void stand_on_mark(Walker *w, int who)
{
    w->remaining = 0;
    w->more_hops = false;
    w->cell = travel_mark(w);
    w->position = (Vector2){w->cell.x,w->cell.y};
    w->left = who == PATRICK ? w->build_left : who == SANDY;
    w->uphill = false;
}

static void stage_spar(Game *g)
{
    Walker *bob = &g->walkers[SPONGEBOB], *sandy = &g->walkers[SANDY];
    Cell a = bob->spar_mark;
    bool reserved = bob->spar_reserved;
    bob->spar_reserved = sandy->spar_reserved = false;
    bob->spar_mark = sandy->spar_mark = (Cell){0};
    Cell other = {a.x+1,a.y-1};
    if ((!reserved || !clear_mark(g,SPONGEBOB,a) || !clear_mark(g,SANDY,other)) &&
        !spar_left(g,&a)) return;
    bob->spar_reserved = sandy->spar_reserved = true;
    bob->spar_mark = a;
    sandy->spar_mark = (Cell){a.x+1,a.y-1};
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!partner(i)) continue;
        Walker *w = &g->walkers[i];
        bool ready = g->day.work[SANDY].phase == WORK_SPAR;
        if (ready) w->elapsed = 0;
        else if (w->phase == EXIT_HOUSE && w->approach >= 0) continue;
        interrupt(w,STROLL);
        w->doorway = 0;
        if (w->approach < 0) w->approach = 0;
        if (ready) stand_on_mark(w,i);
    }
}

static void release_builder(Walker *w)
{
    interrupt(w,STROLL);
    w->build_site = w->doorway = w->approach = 0;
}

// Score in front-facing coordinates so even ties turn with the site.
static void stage_builder(Game *g)
{
    Walker *w = &g->walkers[PATRICK];
    int builder = g->day.builder;
    int lot = builder < -LOT_COUNT || builder > LOT_COUNT ? -1 : abs(builder)-1;
    const CityBranch *branch = lot < 0 ? city_numbered(g->city,branch_builder_station(builder),
                                                      branch_builder_number(builder)) : NULL;
    if (lot < 0 && (!branch || !branch->construction)) {
        g->day.builder = 0;
        release_builder(w);
        return;
    }
    Cell origin = branch ? branch->at : g->day.lots[lot];
    int facing = branch ? branch->facing : day_lot_facing(&g->day,lot);
    bool rear = facing & 2;
    int kind = branch ? chain_kind(branch->station) : lot_kinds[lot];
    Footprint f = branch ? oriented(footprints[kind],facing) :
                           town_footprint(&g->town,footprints,day_lot_index(&g->day,lot));
    int best = INT_MAX;
    for (int y = -2; y <= f.h+1; ++y) {
        for (int x = -2; x <= f.w+1; ++x) {
            int u = rear ? f.w-1-x : x, v = rear ? f.h-1-y : y;
            Cell c = {origin.x+u,origin.y+v};
            if (!lasting_mark(g,PATRICK,c)) continue;
            int dx = f.w-x, dy = f.h-y;
            int cost = 4*(dx*dx+dy*dy);
            if (dx && dy) cost += 8;
            if (!dx && !dy) cost += 6;
            if (facing & 1 ? dy : dx) ++cost;
            if (obscured(&g->town,project(c.x,c.y),rear ? kind : -1)) cost += 12;
            if (cost < best) {
                best = cost;
                w->build_mark = c;
                w->build_left = 2*(u-v) > f.w-f.h;
            }
        }
    }
    interrupt(w,STROLL);
    w->doorway = w->approach = 0;
    if (best == INT_MAX) {
        // No safe landing even by transfer. Construction can continue alone.
        g->day.builder = 0;
        g->dirty = true;
    }
    w->build_site = g->day.builder;
    if (w->build_site > 0) {
        w->elapsed = w->remaining = 0;
        stand_on_mark(w,PATRICK);
    }
}

static void start_exit(Game *g, int who);
static Cell ride_exit(const Game *g, int who, Cell step);

static void cancel_retreat(Game *g)
{
    Walker *w = &g->walkers[SQUIDWARD];
    g->encounters.retreat = g->encounters.retreat_wait = 0;
    if (w->phase == STROLL) interrupt(w,STROLL);
    if (w->phase == ENTER_HOUSE) {
        // Back out from the current fade, using the same reserved step.
        w->phase = EXIT_HOUSE;
        w->doorway = DOOR_TICKS-w->doorway;
        w->left = !w->left;
    }
}

// A changed footprint invalidates future steps, not the position of every
// pedestrian. Retain the current hop unless the new building covers it.
void walk_layout_changed(Game *g, int changed_kind)
{
    g->encounters.snag = false;
    if (g->encounters.retreat) {
        cancel_retreat(g);
        Walker *w = &g->walkers[SQUIDWARD];
        // The house can move across town. Leave him on the original stair.
        if (changed_kind == MOAI && w->phase == EXIT_HOUSE) {
            w->phase = STROLL;
            w->doorway = 0;
            w->position = (Vector2){w->cell.x,w->cell.y};
        }
    }
    g->coin = (CoinDash){0};
    if (g->encounters.rivals.phase) rivalry_end(&g->encounters.rivals,6);
    if (g->walkers[PATRICK].build_site) release_builder(&g->walkers[PATRICK]);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        g->gait[i].step = (Vector2){0};
        if (!day_present(&g->day,i)) continue;
        Walker *w = &g->walkers[i];
        if (w->lagoon_guest) continue;
        if (w->ride && w->phase != STROLL) {
            // A ride stays put from the first step to the last minute, but
            // not while its visitor is still coming back out.
            if (city_rider(g->city,i)) continue;
            // An edit can close the gap between the last paid tick and
            // the end of the fade. Stay near the old step if the ride moved.
            w->cell = ride_exit(g,i,w->cell);
            w->ride = w->doorway = 0;
            w->phase = STROLL;
            w->position = (Vector2){w->cell.x,w->cell.y};
        }
        if (w->sign_wait) {
            if (changed_kind != GOO_SIGN) continue;
            w->sign_wait = 0;
        }
        Cell from = {(int)roundf(w->trail.from.x),(int)roundf(w->trail.from.y)};
        if (w->trail.ticks && (city_at(g->city,from) || city_at(g->city,w->trail.to) ||
                               town_at(&g->town,footprints,from) >= 0 ||
                               town_at(&g->town,footprints,w->trail.to) >= 0))
            w->trail.ticks = 0;
        bool new_arrival = !w->random;
        bool moved_home = changed_kind == destination(g,i).house.kind;
        bool covered = city_at(g->city,w->cell) || town_at(&g->town,footprints,w->cell) >= 0;
        if (w->phase == EXIT_HOUSE && w->approach >= 0) {
            if (moved_home || covered) start_exit(g,i);
            continue;
        }
        if (w->lifting || w->at_work || g->day.visits[i] > 0) {
            if (moved_home || covered) {
                w->position = w->lifting ? lot_center(g,i) : door(destination(g,i));
                w->cell = exit_cell(g,i);
                if (i == REG && w->lifting) {
                    // Off duty he was just stepping back from the wall.
                    w->position = (Vector2){w->cell.x,w->cell.y};
                    w->lifting = false;
                } else if (i == KEVIN && w->lifting) face_street(g,i);
            }
            continue;
        }
        if (w->phase == ENTER_HOUSE) {
            if (!moved_home) continue;
            w->position = (Vector2){w->cell.x,w->cell.y};
        }
        if (i == GENE && g->day.critic.phase == CRITIC_LOOKING) {
            if (spot_cost(g,w->cell) < INFINITY) {
                face_restaurant(g);
                continue;
            }
            day_critic_restart(&g->day);
            g->dirty = true;
        }
        if (new_arrival || covered) {
            Cell c = exit_cell(g,i);
            *w = (Walker){.cell=c,.position={c.x,c.y},.offsite=w->offsite,
                          .random=(g->walk_seed ^ (i+1)*0x9e3779b9u)|1u};
            continue;
        }
        interrupt(w,STROLL);
        if (w->elapsed) {
            Cell dest = w->route[0];
            // Reverse the remaining fraction smoothly if a building has
            // just been pinned in front of this walker.
            if (city_at(g->city,dest) || town_at(&g->town,footprints,dest) >= 0) {
                // A reversed hop would make the newly covered tile Gary's
                // next breadcrumb. Keep the pair on the clear side instead.
                if (i == SPONGEBOB && g->day.leash.ticks > 0 && g->day.leash.kind == LEASH_GARY) {
                    w->position = (Vector2){w->cell.x,w->cell.y};
                    w->elapsed = w->remaining = 0;
                    continue;
                }
                Cell old = w->cell;
                w->cell = dest;
                dest = old;
                w->elapsed = w->duration-w->elapsed;
            }
            w->route[0] = dest;
        }
    }
    if (day_sparring(&g->day)) {
        if (changed_kind == TREEDOME) g->walkers[SPONGEBOB].spar_reserved = false;
        stage_spar(g);
    }
    if (changed_kind == CHUM_BUCKET && g->day.work[PLANKTON].phase == WORK_OUTSIDE)
        stage_parade(g);
    if (g->day.work[REG].phase == WORK_OUTSIDE) stand_guard(g);
    if (g->day.builder > 0) stage_builder(g);
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (g->walkers[i].lagoon_guest) stage_lagoon(g,i);
    gary_layout_changed(g);
}

enum { EXIT_RADIUS = 3, EXIT_SIDE = 2*EXIT_RADIUS+1 };
typedef struct { Cell cell; int cost; } Landing;
typedef struct {
    Landing choices[EXIT_SIDE*EXIT_SIDE];
    int count;
    size_t area;
} RideLandings;

// A failed route has explored the whole connected area. Don't try another
// landing in the same enclosure, even if it has several walkable neighbors.
static void enclosed(const CitySearch *visited, size_t count, void *context)
{
    RideLandings *spots = context;
    spots->area = count;
    for (int i = 0; i < spots->count; ++i)
        if (city_route_visited(visited,spots->choices[i].cell)) spots->choices[i].cost = INT_MAX;
}

// Keep the nearest clear landing with a walk back to the resident's door.
// If the door itself is sealed, prefer the most room to walk. The protected
// step is still the fallback when every nearby landing is taken.
static Cell ride_exit(const Game *g, int who, Cell step)
{
    Object house = destination(g,who).house;
    CityId home = city_at(g->city,(Cell){house.x,house.y});
    RideLandings spots = {0};
    for (int y = -EXIT_RADIUS; y <= EXIT_RADIUS; ++y)
        for (int x = -EXIT_RADIUS; x <= EXIT_RADIUS; ++x) {
            int64_t u = (int64_t)step.x+x, v = (int64_t)step.y+y;
            if (u < INT_MIN || u > INT_MAX || v < INT_MIN || v > INT_MAX) continue;
            Cell c = {(int)u,(int)v};
            int cost = x*x+y*y;
            // In a crowd try normal spacing first, then the shoulder clearance
            // used for passing. Never land on another walker's stride.
            if (!walkable(g,c) || clearing(&g->day,c)) continue;
            if (!clear_hop(g,who,c,c)) {
                if (blocker(g,who,c,c,true) >= 0) continue;
                cost += 2*EXIT_RADIUS*EXIT_RADIUS+1;
            }
            spots.choices[spots.count++] = (Landing){c,cost};
        }
    Cell result = step;
    size_t best = 0;
    for (;;) {
        int next = -1;
        for (int i = 0; i < spots.count; ++i)
            if (spots.choices[i].cost < (next < 0 ? INT_MAX : spots.choices[next].cost)) next = i;
        if (next < 0) return result;
        Cell c = spots.choices[next].cell;
        spots.choices[next].cost = INT_MAX;
        spots.area = 1;
        CityRoute route = city_route_probe(g->city,c,home,enclosed,&spots);
        bool connected = route.status == CITY_ROUTE_ENTRANCE;
        city_route_free(&route);
        if (connected) return c;
        if (spots.area > best) {
            best = spots.area;
            result = c;
        }
    }
}

static void start_exit(Game *g, int who)
{
    Walker *w = &g->walkers[who];
    Vector2 from = entrance(g,who);
    w->at_work = false;
    w->cell = w->ride ? ride_exit(g,who,w->cell) : exit_cell(g,who);
    w->position = from;
    w->phase = EXIT_HOUSE;
    w->doorway = 0;
    w->left = w->cell.x-from.x < w->cell.y-from.y;
}

void walk_home_arrival(Game *g, int who)
{
    if (who != PEARL && who != NEPTUNE && who != GENE && who != MAN_RAY) return;
    g->walkers[who] = (Walker){.random=(g->walk_seed ^ (who+1)*0x9e3779b9u)|1u,
                              .arriving=true};
    start_exit(g,who);
}

static void doorstep(Game *g, int who)
{
    Walker *w = &g->walkers[who];
    Destination target = destination(g,who);
    Vector2 inside = entrance(g,who);
    bool entering = w->phase == ENTER_HOUSE, guard = who == REG && w->lifting;
    float progress = (float)++w->doorway / DOOR_TICKS;
    // A transfer pops straight to the front step. Keep the street cell for
    // the departure puff, but show the entire shrinking pose at the home.
    Vector2 step = guard ? w->post : (Vector2){w->cell.x,w->cell.y};
    if (entering && w->teleport) {
        float dir = target.facing & 2 ? -1 : 1;
        step = (Vector2){inside.x+dir*(target.facing & 1 ? .2f : .4f),
                         inside.y+dir*(target.facing & 1 ? .4f : .2f)};
    }
    float t = entering ? progress : 1-progress;
    w->position = (Vector2){step.x+(inside.x-step.x)*t,step.y+(inside.y-step.y)*t};
    if (entering) w->left = inside.x-step.x < inside.y-step.y;
    if (w->doorway != DOOR_TICKS) return;
    if (entering) {
        w->position = inside;
        if (w->ride) {
            city_ride_enter(g->city,city_rider(g->city,who)->id);
            // The next outing gets its own full wait, even after a blocked gate.
            w->outing_wait = w->outing_delay = 0;
            g->dirty = true;
            return;
        }
        if (who == SQUIDWARD && g->encounters.retreat) {
            g->encounters.sign = 24*SIM_HZ;
            g->encounters.disturbances = 0;
            g->encounters.retreat = 1+2*SIM_HZ;
            return;
        }
        if (outing_busy(&g->day,who)) {
            if (day_outing_enter(&g->day,who)) enter_venue(g,who,outing_defs[g->day.outing.kind].lot);
            else start_exit(g,who);
            g->dirty = true;
            return;
        }
        w->cell = exit_cell(g,who);
        if (day_working(&g->day,who)) {
            w->venue = work_venue(&g->day,who);
            if (!day_work_enter(&g->day,who)) start_exit(g,who);
            else if (who == KEVIN || (who == PATRICK && !g->day.stash)) stand_on_lot(g,who);
            else if (who == REG) {
                // Reg clocks in, then comes back out to his place by the door.
                stand_guard(g);
                w->phase = EXIT_HOUSE;
                w->position = inside;
                w->left = w->post.x-inside.x < w->post.y-inside.y;
            } else {
                w->at_work = true;
                if (who == MAN_RAY) g->speech |= SPEECH_RAY_ENTER;
            }
        } else {
            g->day.visits[who] = VISIT_TICKS;
        }
        g->dirty = true;
    } else if (guard) {
        w->phase = STROLL;
        w->doorway = 0;
        face_street(g,who);
    } else {
        if (w->arriving) {
            w->arriving = false;
            g->celebration_left[who] = CELEBRATION_TICKS;
        }
        w->lifting = false;
        w->venue = w->ride = 0;
        w->phase = STROLL;
        w->rest = SIM_HZ/2;
        w->teleport = false;
    }
}

static void hop(Game *g, int who, bool working)
{
    Walker *w = &g->walkers[who];
    Cell dest = w->route[w->remaining-1];
    int dx = dest.x-w->cell.x, dy = dest.y-w->cell.y;
    w->left = dx < dy;
    w->uphill = dx + dy < 0;
    float t = (float)++w->elapsed / w->duration;
    w->position = (Vector2){w->cell.x+t*dx, w->cell.y+t*dy};
    if (w->elapsed == w->duration) {
        w->cell = dest;
        w->elapsed = 0;
        if (w->passing) --w->passing;
        if (!--w->remaining && w->phase == STROLL && !working && !g->day.visits[who] &&
            (patrolling(g,who) ? who == PATRICK && !outside_stroll(g,who)
                               : !outside_stroll(g,who) || can_explore(g,who))) {
            w->rest = SIM_HZ/2 + roll(w,2*SIM_HZ);
            // Don't linger at the edge of a neighbor's clearance buffer:
            // they may have no other way off this tile.
            for (int j = 0; j < 4; ++j) {
                Cell c = {dest.x+dirs[j].x,dest.y+dirs[j].y};
                if (!clear_hop(g,who,dest,c)) {
                    w->rest = SIM_HZ/2;
                    break;
                }
            }
        }
    }
}

static bool on_mark(const Walker *w)
{
    Cell mark = travel_mark(w);
    return w->phase == STROLL && !w->elapsed &&
           w->cell.x == mark.x && w->cell.y == mark.y;
}

static bool clear_lane(const Game *g, Cell from, Cell c)
{
    return walkable(g,c) && !clearing(&g->day,c) && blocker(g,-1,from,c,true) < 0;
}

// Each step gains 32 projected pixels in the same direction. This keeps
// the pair readable around corners, even on a rear-facing approach. At
// most two choices per step; prefer paving and runs clear of tall scenery.
static void extend_lane(Game *g, Cell *lane, int n, int side, int score, int *best)
{
    Rivalry *r = &g->encounters.rivals;
    if (n >= HEAD_START+4) {
        // Favor a getaway toward the Bucket, especially when two streets
        // are equally clear. Don't send Plankton on a long detour home.
        Cell home = g->neighbors[PLANKTON];
        int distance = abs(home.x-lane[n].x)+abs(home.y-lane[n].y);
        int value = score - 2*distance;
        if (n > r->length || (n == r->length && value > *best)) {
            *best = value;
            r->length = n;
            memcpy(r->lane,lane,(n+1)*sizeof *lane);
        }
    }
    if (n == RUN_LENGTH) return;
    Cell from = lane[n];
    Cell next[] = {{from.x+side,from.y},{from.x,from.y-side}};
    for (int i = 0; i < 2; ++i) {
        Cell c = next[i];
        if (!clear_lane(g,from,c)) continue;
        lane[n+1] = c;
        int value = (paved(g,c) ? 5 : 0) +
                    (walk_obscured(&g->town,project(c.x,c.y)) ? 0 : 3);
        extend_lane(g,lane,n+1,side,score+value,best);
    }
}

static bool valid_stride(const Walker *w)
{
    return !w->elapsed || (w->remaining > 0 && w->remaining <= TOWN_SIZE*TOWN_SIZE &&
                           w->elapsed > 0 && w->elapsed < w->duration);
}

static Cell landing_cell(const Walker *w)
{
    return w->elapsed ? w->route[w->remaining-1] : w->cell;
}

// Both approaches and the escape lane must share a connected patch of
// ground. Moving traffic is checked separately, one hop at a time.
static bool escape_lane(Game *g)
{
    bool reachable[TOWN_SIZE*TOWN_SIZE] = {0};
    Cell queue[TOWN_SIZE*TOWN_SIZE];
    Cell start = landing_cell(&g->walkers[KRABS]), other = landing_cell(&g->walkers[PLANKTON]);
    Destination shop = destination(g,KRABS);
    Cell origin = window_origin(g,(Cell){shop.house.x,shop.house.y});
    int from = window_index(origin,start), to = window_index(origin,other);
    if (from < 0 || to < 0 || !walkable(g,start) || !walkable(g,other)) return false;
    queue[0] = start;
    reachable[from] = true;
    int count = 1;
    for (int i = 0; i < count; ++i) {
        for (int j = 0; j < 4; ++j) {
            Cell c = {queue[i].x+dirs[j].x,queue[i].y+dirs[j].y};
            int slot = window_index(origin,c);
            if (slot < 0 || reachable[slot] || !walkable(g,c) || clearing(&g->day,c)) continue;
            reachable[slot] = true;
            queue[count++] = c;
        }
    }
    if (!reachable[to]) return false;
    Vector2 entrance = door(shop);
    Footprint f = oriented(footprints[KRUSTY_KRAB],shop.facing);
    int best = INT_MIN;
    int edge = shop.facing & 1 ? f.w : f.h;
    for (int i = 0; i < edge; ++i) {
        int u = shop.facing & 2 ? -1 : f.w;
        int v = shop.facing & 2 ? -1 : f.h;
        Cell c = {shop.house.x+(shop.facing & 1 ? i : u),
                  shop.house.y+(shop.facing & 1 ? v : i)};
        int slot = window_index(origin,c);
        if (slot < 0 || !reachable[slot] || !clear_lane(g,c,c)) continue;
        Cell lane[RUN_LENGTH+1] = {c};
        int score = -(int)(7*hypotf(c.x-entrance.x,c.y-entrance.y));
        extend_lane(g,lane,0,1,score,&best);
        extend_lane(g,lane,0,-1,score,&best);
    }
    return best != INT_MIN;
}

static bool stroll_free(const Game *g, int who)
{
    const Walker *w = &g->walkers[who];
    return resident_available(g,who) && w->phase == STROLL && !w->offsite && !w->at_work &&
           !day_working(&g->day,who) && !g->day.visits[who] && !reacting(g,who) &&
           !(g->focus_left > 0 && g->focus_who == who);
}

static bool at_cell(const Walker *w, Cell c)
{
    return !w->elapsed && w->cell.x == c.x && w->cell.y == c.y;
}

// Probe from the end of the frozen hop without consuming the stroll's RNG
// or modifying its route. Recheck at release, since traffic may have moved.
static bool retreat_route(const Game *g, Walker *route)
{
    const Walker *w = &g->walkers[SQUIDWARD];
    if (g->mode != STORY || !stroll_free(g,SQUIDWARD) ||
        g->clarinet_left || day_trip(&g->day,SQUIDWARD) >= 0 || !valid_stride(w)) return false;
    Destination home = destination(g,SQUIDWARD);
    int index = town_at(&g->town,footprints,(Cell){home.house.x,home.house.y});
    if (index < 0 || g->town.objects[index].kind != MOAI ||
        g->town.objects[index].x != home.house.x || g->town.objects[index].y != home.house.y ||
        g->town.flipped[index] != home.facing) return false;
    route->cell = landing_cell(w);
    route->random = w->random;
    return walkable(g,route->cell) && !clearing(&g->day,route->cell) &&
           blocker(g,SQUIDWARD,route->cell,route->cell,true) < 0 &&
           plan_route(g,SQUIDWARD,&home,route);
}

bool walk_can_retreat(const Game *g)
{
    Walker route;
    return !g->encounters.retreat && retreat_route(g,&route);
}

static bool plan_retreat(Game *g)
{
    Walker route;
    if (!retreat_route(g,&route)) return false;
    Walker *w = &g->walkers[SQUIDWARD];
    interrupt(w,STROLL);
    if (w->elapsed) route.route[route.remaining++] = route.cell;
    w->remaining = route.remaining;
    memcpy(w->route,route.route,w->remaining*sizeof *w->route);
    g->encounters.retreat = 1;
    return true;
}

bool walk_retreat(Game *g)
{
    return !g->encounters.retreat && plan_retreat(g);
}

static void retreat_step(Game *g)
{
    Walker *w = &g->walkers[SQUIDWARD];
    int *wait = &g->encounters.retreat_wait;
    // Replan around moving traffic. After a short yield, allow a narrow
    // pass using the same two-endpoint reservation as the Lagoon crew.
    // Even a completely sealed entrance must eventually release him.
    if (g->encounters.retreat < 0) {
        if (++*wait >= 5*SIM_HZ) cancel_retreat(g);
        else if (*wait % (SIM_HZ/5) == 1) plan_retreat(g);
        return;
    }
    if (g->encounters.retreat > 1) {
        if (--g->encounters.retreat == 1) {
            w->phase = EXIT_HOUSE;
            w->doorway = 0;
            w->left = !w->left;
        }
    } else if (w->remaining) {
        if (!w->elapsed) {
            Cell next = w->route[w->remaining-1];
            if (clearing(&g->day,next) || !walkable(g,next)) {
                cancel_retreat(g);
                return;
            }
            if (blocker(g,SQUIDWARD,w->cell,next,true) >= 0) {
                g->encounters.retreat = -1;
                return;
            }
            w->duration = 12;
        }
        hop(g,SQUIDWARD,true);
    } else {
        if (w->phase == STROLL) {
            w->phase = ENTER_HOUSE;
            w->doorway = 0;
        }
        doorstep(g,SQUIDWARD);
        if (w->phase == STROLL) g->encounters.retreat = *wait = 0;
    }
}

enum { COIN_NOTICE = SIM_HZ/2, COIN_HOP = 9, COIN_CATCH = SIM_HZ*3/4 };

static bool coin_free(const Game *g)
{
    return g->mode == STORY && !g->encounters.rivals.phase && stroll_free(g,KRABS) &&
           g->day.work[KRABS].phase == WORK_IDLE && day_trip(&g->day,KRABS) < 0;
}

bool coin_start(Game *g, unsigned seed)
{
    if (g->coin.left || !coin_free(g)) return false;
    Walker *w = &g->walkers[KRABS];
    // Let him land his current stride before he turns to look at the coin.
    if (!valid_stride(w)) return false;
    Cell start = landing_cell(w);
    if (!clear_mark(g,KRABS,start) || walk_obscured(&g->town,project(start.x,start.y))) return false;
    Cell home = g->neighbors[KRABS];
    bool local = !wider_town(g);
    int first = random_below(&seed,4), length = 3+random_below(&seed,3);
    for (int i = 0; i < 4; ++i) {
        Cell dir = dirs[(first+i)%4], c = start;
        int n = 0;
        for (; n < length; ++n) {
            Cell next = {c.x+dir.x,c.y+dir.y};
            if ((local && abs(next.x-home.x)+abs(next.y-home.y) > WALK_RANGE) ||
                !clear_mark(g,KRABS,next) || !clear_hop(g,KRABS,c,next) ||
                walk_obscured(&g->town,project(next.x,next.y))) break;
            c = next;
        }
        if (n < 3) continue;
        interrupt(w,STROLL);
        int landing = w->elapsed ? w->duration-w->elapsed : 0;
        g->coin = (CoinDash){.target=c,.step=dir,.run_ticks=n*COIN_HOP,
                             .left=landing+COIN_NOTICE+n*COIN_HOP+COIN_CATCH};
        return true;
    }
    return false;
}

// Only commit one hop at a time. On interruption the ordinary walker owns
// the unfinished fraction, with no route or pause left to unwind.
static void coin_walk(Game *g)
{
    Walker *w = &g->walkers[KRABS];
    CoinDash *coin = &g->coin;
    if (w->elapsed) {
        hop(g,KRABS,true);
    } else if (coin->left > COIN_CATCH+coin->run_ticks) {
        w->left = coin->step.x < coin->step.y;
        w->uphill = false;
    } else if (coin->left > COIN_CATCH) {
        Cell next = {w->cell.x+coin->step.x,w->cell.y+coin->step.y};
        if (!clear_mark(g,KRABS,next) || !clear_hop(g,KRABS,w->cell,next)) {
            coin->left = 0;
            return;
        }
        w->route[0] = next;
        w->remaining = 1;
        w->duration = COIN_HOP;
        hop(g,KRABS,true);
    }
    if (--coin->left == COIN_CATCH) w->uphill = false;
}

void draw_coin(const Game *g, const Art *art)
{
    const CoinDash *coin = &g->coin;
    if (!coin->left || !coin_free(g)) return;
    Vector2 p = cell_screen(g->camera,coin->target.x,coin->target.y);
    float z = zoom_scale(g->camera.zoom);
    float t = fmaxf(0,1-(float)coin->left/COIN_CATCH);
    // Bob just over the sand, then scoop up to the leading claw and vanish.
    float lift = fminf(1,2*t);
    float side = g->walkers[KRABS].left ? -1 : 1;
    p.x += side*22*z*lift;
    p.y -= z*(12+3*sinf((coin->left-COIN_CATCH)*.3f)*(1-lift)+23*lift+10*sinf(PI*lift));
    float size = 25*z*fminf(1,4*(1-t));
    Texture2D tex = art->ui[UI_COINS];
    DrawTexturePro(tex,(Rectangle){0,0,tex.width,tex.height},(Rectangle){p.x,p.y,size,size},
                   (Vector2){size/2,size/2},side*24*lift,WHITE);
}

bool rivalry_start(Game *g)
{
    Rivalry *r = &g->encounters.rivals;
    Walker *k = &g->walkers[KRABS], *p = &g->walkers[PLANKTON];
    if (r->phase || r->retry || g->coin.left || g->encounters.left ||
        g->mode != STORY || g->tool != BROWSE || g->panel != NO_PANEL ||
        (g->pressed && !g->panning) || g->drag_food >= 0 || g->activity_open ||
        !stroll_free(g,KRABS) || !stroll_free(g,PLANKTON) ||
        !valid_stride(k) || !valid_stride(p)) return false;
    if (!escape_lane(g)) {
        rivalry_end(r,3);
        return false;
    }
    interrupt(k,STROLL);
    interrupt(p,STROLL);
    r->phase = RIVAL_APPROACH;
    r->plankton = HEAD_START;
    r->ticks = 24*SIM_HZ;
    return true;
}

static void rivalry_tick(Game *g, bool held)
{
    Rivalry *r = &g->encounters.rivals;
    if (g->mode != STORY) return;
    if (r->retry) {
        if (!held && (r->retry > 1 || !resident_available(g,PLANKTON) ||
                      g->walkers[PLANKTON].offsite || !outside_stroll(g,PLANKTON))) --r->retry;
        return;
    }
    if (!r->phase) return;
    if (g->tool != BROWSE || !stroll_free(g,PLANKTON) || !stroll_free(g,KRABS)) {
        rivalry_end(r,6);
        return;
    }
    if (held) return;
    Walker *k = &g->walkers[KRABS], *p = &g->walkers[PLANKTON];
    if (r->phase == RIVAL_CAUGHT) {
        if (--r->ticks) return;
        r->phase = RIVAL_RUN;
        r->ticks = 5*SIM_HZ;
    } else if (!--r->ticks) {
        rivalry_end(r,6);
        return;
    }
    if (!at_cell(k,r->lane[r->krabs]) || !at_cell(p,r->lane[r->plankton])) return;
    if (r->phase == RIVAL_APPROACH) {
        r->phase = RIVAL_CAUGHT;
        r->ticks = 3*SIM_HZ/2;
        k->left = r->lane[1].x-r->lane[0].x < r->lane[1].y-r->lane[0].y;
        p->left = !k->left;
        k->uphill = p->uphill = false;
    } else if (r->plankton == r->length) {
        // Give the rivals a few minutes to resume ordinary town life.
        // Sample their changing walk seeds without consuming a roll.
        unsigned jitter = (p->random ^ k->random ^ g->walk_seed) * 2654435761u;
        rivalry_end(r,150+(int)((jitter >> 16)%121));
    } else {
        // Start both hops together or yield together. The lane guarantees
        // two cells of separation, even when another walker cuts in.
        if (!clear_lane(g,k->cell,r->lane[r->krabs+1]) ||
            !clear_lane(g,p->cell,r->lane[r->plankton+1])) return;
        ++r->krabs;
        ++r->plankton;
    }
}

// Own only the current hop. A delivery, new assignment or selection can
// give control back immediately without leaving a scripted route behind.
static void rival_walk(Game *g, int who)
{
    Walker *w = &g->walkers[who];
    Rivalry *r = &g->encounters.rivals;
    Cell target = r->lane[who == KRABS ? r->krabs : r->plankton];
    if (at_cell(w,target)) return;
    if (!w->elapsed) {
        if (w->rest) {
            --w->rest;
            return;
        }
        Cell next = target;
        if (r->phase == RIVAL_APPROACH)
            next = pursuit(g,who,w->cell,(Vector2){target.x,target.y});
        if (at_cell(w,next)) {
            w->rest = SIM_HZ/6;
            return;
        }
        w->route[0] = next;
        w->remaining = 1;
        w->duration = r->phase == RIVAL_RUN ? 10 : 16;
    }
    hop(g,who,true);
}

static void gather(Game *g, int who)
{
    Walker *w = &g->walkers[who];
    if (on_mark(w)) {
        stand_on_mark(w,who);
        return;
    }
    if (!w->elapsed && w->approach >= 0) {
        Cell mark = travel_mark(w);
        Cell next = w->cell;
        if (expanded(g)) {
            // Sites and sparring reserve exact cells, sometimes many parcels
            // away. Keep moving on a valid route; only an impasse needs a puff.
            if (!w->remaining) {
                CityRoute route = city_route_cell(g->city,w->cell,mark);
                copy_leg(w,route);
                city_route_free(&route);
            }
            if (w->remaining) {
                next = w->route[w->remaining-1];
                if (!walkable(g,next) || (!clear_hop(g,who,w->cell,next) && !pass_neighbor(g,who,false)))
                    w->remaining = w->passing = 0;
            }
        }
        if (!w->remaining) {
            // A stationary neighbor can block the same street every time
            // Patrick returns from a sidestep. Bound only those detours;
            // an unobstructed walk across the city has no time limit.
            next = w->cell;
            if (w->approach < 4*SIM_HZ || (expanded(g) && !w->build_site)) {
                next = pursuit(g,who,w->cell,(Vector2){mark.x,mark.y});
                if (expanded(g) && w->build_site) w->approach += pace[who].return_ticks;
            }
        }
        if (next.x == w->cell.x && next.y == w->cell.y) {
            // Use the puff animation in reverse, then forward at the mark.
            // Never run doorstep(), which would enter the resident's home.
            w->approach = -2*DOOR_TICKS;
            w->phase = EXIT_HOUSE;
            w->teleport = true;
        } else {
            if (!w->remaining) {
                w->route[0] = next;
                w->remaining = 1;
            }
            w->duration = who == PATRICK ? pace[who].return_ticks : who == SPONGEBOB ? 13 : 15;
        }
    }
    if (w->approach < 0) {
        w->doorway = abs(++w->approach+DOOR_TICKS);
        if (!w->doorway) stand_on_mark(w,who);
        if (!w->approach) {
            interrupt(w,STROLL);
            w->doorway = 0;
        }
    } else {
        if (!expanded(g) || (!w->build_site && w->approach < 4*SIM_HZ)) ++w->approach;
        hop(g,who,true);
        if (on_mark(w)) stand_on_mark(w,who);
    }
}

static bool beach_free(const Game *g, int who)
{
    const FirstDay *d = &g->day;
    if (g->lagoon_delay || g->mode != STORY || d->lagoon.phase != LAGOON_HOME ||
        !day_destination_open(d,LAGOON)) return false;
    // Let the player pan to follow a walker or open the beach ahead of them.
    if (!g->lagoon_walker && (g->tool != BROWSE || (g->pressed && !g->panning) ||
        g->drag_food >= 0 || g->activity_open || (g->panel != NO_PANEL &&
        !(g->panel == DESTINATION_PANEL && g->destination.mode == DEST_BROWSE)))) return false;
    // Leave ready pickups and their participants in town until collection.
    if (!stroll_free(g,who) || encounter_holds(g,who) || (who == KRABS && g->coin.left) ||
        day_job(d,who).phase != WORK_IDLE || day_trip(d,who) >= 0 ||
        (d->school.members & resident_bit(who)) || (who < MOMENT_BONUS_SHIFT && (d->moments & (1<<who))) ||
        (who == SPONGEBOB && (d->leash.kind || d->work[SANDY].phase == WORK_SPAR_READY)) ||
        (who == PLANKTON && d->lab_ticks) || (who == LARRY && d->beach.kind) ||
        (who == SANDY && d->beach.kind == CONTEST) ||
        (g->police_grin && (is_officer(who) || who == PATRICK))) return false;
    return true;
}

typedef enum { SIGN_BLOCKED, SIGN_WALKING, SIGN_REACHED } SignWalk;

// Commit only the hop underfoot. A city route can span hundreds of parcels,
// so reuse its remaining steps until traffic or an edit changes the approach.
static SignWalk sign_step(Game *g, int who)
{
    Walker *w = &g->walkers[who];
    Cell sign = g->day.lots[LAGOON_LOT];
    if (!w->sign_route) interrupt(w,STROLL);
    if (!w->elapsed && abs(w->cell.x-sign.x)+abs(w->cell.y-sign.y) != 1) {
        if (w->remaining) {
            Cell next = w->route[w->remaining-1];
            if (!walkable(g,next) || !clear_hop(g,who,w->cell,next)) interrupt(w,STROLL);
        }
        if (!w->remaining && !plan_lagoon(g,who)) return SIGN_BLOCKED;
        if (expanded(g)) w->sign_route = true;
        else if (w->remaining) {
            w->route[0] = w->route[w->remaining-1];
            w->remaining = 1;
        }
    }
    if (w->remaining) hop(g,who,true);
    if (w->elapsed || abs(w->cell.x-sign.x)+abs(w->cell.y-sign.y) != 1) return SIGN_WALKING;
    if (w->sign_route) interrupt(w,STROLL);
    if (!clear_mark(g,who,w->cell)) return SIGN_BLOCKED;
    w->left = sign.x-w->cell.x < sign.y-w->cell.y;
    return SIGN_REACHED;
}

static bool beach_outing(Game *g, int who)
{
    if (!g->lagoon_walker) {
        if (!beach_free(g,who) || random_below(&g->lagoon_seed,3)) return false;
    } else if (g->lagoon_walker != who+1) return false;
    SignWalk state = sign_step(g,who);
    if (state == SIGN_WALKING || (state == SIGN_REACHED && g->drag_food >= 0)) {
        g->lagoon_walker = who+1;
        return true;
    }
    g->lagoon_walker = 0;
    if (state == SIGN_BLOCKED || !day_lagoon_visit(&g->day,who)) return false;
    g->lagoon_delay = lagoon_quiet(g);
    g->walkers[who].lagoon_guest = g->walkers[who].offsite = true;
    g->dirty = true;
    return true;
}

// Unlike an incidental detour, an assigned shift waits for traffic. The
// contest starts only when both partners have reached the same entrance.
static void beach_crew(Game *g)
{
    BeachJob *job = &g->day.beach;
    int crew[] = {LARRY,SANDY};
    int count = job->kind == CONTEST ? 2 : 1;
    bool ready = true, blocked = false;
    int first = -1;
    for (int i = 0; i < count; ++i) {
        int who = crew[i];
        Walker *w = &g->walkers[who];
        if (w->sign_wait) {
            if (w->sign_wait < SIGN_STEP) ++w->sign_wait;
            continue;
        }
        if (enjoying_meal(g,who) || (g->focus_left > 0 && g->focus_who == who)) {
            ready = false;
            continue;
        }
        SignWalk state = sign_step(g,who);
        if (state == SIGN_REACHED) first = who;
        ready &= state == SIGN_REACHED;
        blocked |= state == SIGN_BLOCKED;
    }
    if (!ready && first >= 0 && g->drag_food < 0)
        g->walkers[first].sign_wait = 1;
    if (blocked) {
        if (++g->beach_blocked < TRIP_LIMIT) return;
        for (int i = 0; i < count; ++i)
            if (g->walkers[crew[i]].sign_wait) stage_lagoon(g,crew[i]);
        job->kind = job->travel = job->ticks = 0;
    } else {
        g->beach_blocked = 0;
        if (!ready || (g->panel == NO_PANEL && g->drag_food >= 0)) return;
        job->travel = BEACH_TRAVEL;
        for (int i = 0; i < count; ++i) {
            Walker *w = &g->walkers[crew[i]];
            w->lagoon_guest = w->offsite = true;
        }
    }
    g->beach_blocked = 0;
    g->dirty = true;
}

// Squilliam finishes the step underfoot before each look into the mirror.
static void groom(Walker *w)
{
    if (w->rest || ++w->groomed < GROOM_STROLL || w->elapsed) return;
    w->groomed = 0;
    w->rest = GROOM_TICKS;
}

static void advance(Game *g, int who, int trip, bool working)
{
    Walker *w = &g->walkers[who];
    bool marching = who == PLANKTON && g->day.work[who].phase == WORK_OUTSIDE;
    w->breath = fmodf(w->breath + (2.4f + .2f*who)/SIM_HZ, 2*PI);
    if (g->lagoon_walker == who+1 && beach_outing(g,who)) return;
    if (w->sign_route) interrupt(w,STROLL);
    if (expanded(g) && !w->elapsed && w->remaining && !walkable(g,w->route[w->remaining-1]))
        interrupt(w,STROLL);
    if ((trip >= 0) != (w->phase == FISHING))
        interrupt(w,trip >= 0 ? FISHING : STROLL);
    // Finish the current fractional step before replacing the route.
    bool leash = who == SPONGEBOB && g->day.leash.ticks > 0;
    if (leash && w->phase == RETURN_HOME) interrupt(w,STROLL);
    if (roaming(g,who)) {
        // Keep the normal street planner and passing rules, but skip idle
        // pauses and leave any pending rent trip queued until the job ends.
        if (who == SQUILLIAM) groom(w);
        else if (!w->remaining) w->rest = 0;
    } else if (w->phase == STROLL && !w->elapsed && (working || g->day.visits[who] < 0) &&
        (!w->rest || (working ? !day_job(&g->day,who).ticks && !w->outing_wait : g->day.visits[who] == -1)))
        commute(g,who);
    if (w->phase == RETURN_HOME && !w->remaining && w->more_hops) commute(g,who);
    if (who == PLANKTON && w->phase == RETURN_HOME && !w->elapsed) {
        // Even a street approach or a traffic detour can meet the shop
        // before its planned endpoint. Stay on that tile, outside the door.
        Destination shop = destination(g,who);
        if (at_entrance(w->cell,shop) || (!w->remaining && beside(w->cell,shop))) {
            interrupt(w,STROLL);
            if (day_work_enter(&g->day,who)) g->dirty = true;
            return;
        }
        if (!w->remaining) commute(g,who);
    } else if (w->phase == RETURN_HOME && !w->remaining) {
        if (begin_inspection(g,who)) return;
        w->phase = ENTER_HOUSE;
        w->doorway = 0;
    }
    if (w->phase == ENTER_HOUSE || w->phase == EXIT_HOUSE) {
        doorstep(g,who);
        return;
    }
    if (w->rest) {
        --w->rest;
        return;
    }
    if (!w->elapsed && trip >= 0) {
        chase(g,who,trip);
        if (!w->remaining) return;
    } else if (!w->elapsed) {
        // Starting a clearing job doesn't trigger a layout refresh. Replan
        // from the last completed hop if the next tile has been reserved.
        if (w->remaining && w->phase == STROLL && !roaming(g,who) && !patrolling(g,who) &&
            clearing(&g->day,w->route[w->remaining-1]))
            w->remaining = w->passing = 0;
        if (w->remaining) {
            Cell next = w->route[w->remaining-1];
            bool patrol = patrolling(g,who) || (g->police_grin && (is_officer(who) || who == PATRICK));
            bool shoulder = patrol || (w->phase == RETURN_HOME &&
                             (w->passing || use_door_route(&g->day,who)));
            int other = blocker(g,who,w->cell,next,shoulder);
            if (other >= 0 && following(g,who,next,other)) {
                w->rest = 1;
                return;
            }
            // A normal shoulder pass could carry the march out of its lane.
            if (other >= 0 && (marching || !pass_neighbor(g,who,patrol))) {
                if (w->phase == RETURN_HOME) {
                    // Someone may now be standing on the planned stair. A
                    // local pass can't rejoin a route whose endpoint is busy.
                    if (w->outing_delay >= SIM_HZ ||
                        (use_door_route(&g->day,who) && (working ? day_job(&g->day,who).ticks > SIM_HZ :
                                                     -g->day.visits[who] > 4*SIM_HZ))) {
                        Destination station = destination(g,who);
                        if (who != GENE || g->day.critic.phase != CRITIC_GOING || !plan_spot(g))
                            plan(g,who,&station);
                    }
                    w->rest = SIM_HZ/4 + (int)roll(w,6);
                    return;
                }
                // Yield onto a clear route when no local pass can rejoin.
                w->remaining = w->passing = 0;
            }
        }
        if (!w->remaining && w->phase == STROLL) {
            if (beach_outing(g,who)) return;
            plan(g,who,NULL);
        }
        if (!w->remaining) {
            w->rest = SIM_HZ/4 + (int)roll(w,6);
            return;
        }
    }
    if (leash && g->day.leash.kind == LEASH_GARY) {
        if (gary_wait(g)) return;
        // A walk can be assigned halfway through an ordinary stride.
        if (w->elapsed && w->duration != GARY_PACE)
            w->elapsed = w->elapsed*GARY_PACE/w->duration;
        w->duration = GARY_PACE;
    } else if (who == SPONGEBOB && !w->elapsed && w->duration == GARY_PACE) {
        w->duration = (int)(pace[who].stroll_seconds*SIM_HZ);
    }
    hop(g,who,working);
}

// One tick on the way to a ride and through its gate. An edit costs a new route,
// and people cost a moment: on a narrow pier the visitor squeezes past. Only time
// without any way there counts toward the usual limit.
static void visit_ride(Game *g, int who, const Ride *r)
{
    Walker *w = &g->walkers[who];
    if (w->ride != (int)r->kind+1) {
        interrupt(w,STROLL);
        w->outing_wait = w->outing_delay = 0;
        w->ride = (int)r->kind+1;
    }
    Cell gate = ride_step(r->kind,r->at,r->facing);
    if (w->phase == STROLL && at_cell(w,gate)) {
        interrupt(w,ENTER_HOUSE);
        w->doorway = w->outing_delay = 0;
    }
    if (w->phase == ENTER_HOUSE) {
        doorstep(g,who);
        return;
    }
    if (!w->elapsed && !w->rest) {
        if (w->remaining && !walkable(g,w->route[w->remaining-1])) interrupt(w,STROLL);
        if (!w->remaining) {
            CityRoute route = city_route_cell(g->city,w->cell,gate);
            copy_leg(w,route);
            city_route_free(&route);
            w->duration = pace[who].return_ticks;
        }
        // Only the first person in the way costs that moment. blocker() reads the
        // delay, so ask without it whether there is room for everybody again.
        const int delay = w->outing_delay;
        w->outing_delay = 0;
        if (!w->remaining || !clear_hop(g,who,w->cell,w->route[w->remaining-1])) {
            w->outing_delay = delay;
            if (!w->remaining || (delay < 2*SIM_HZ && !clear_hop(g,who,w->cell,w->route[w->remaining-1]) &&
                                  !pass_neighbor(g,who,false)))
                w->rest = SIM_HZ/4;
        }
    }
    if (!w->rest) {
        hop(g,who,true);
        return;
    }
    --w->rest;
    ++w->outing_delay;
    if (w->remaining || ++w->outing_wait < TRIP_LIMIT) return;
    w->ride = w->outing_wait = w->outing_delay = 0;
    city_ride_abandon(g->city,r->id);
    g->dirty = true;
}

// A partner already on the threshold backs out of the same doorway.
static void turn_back(Game *g, int who, int venue)
{
    Walker *w = &g->walkers[who];
    if (w->at_work) start_exit(g,who);
    else if (w->phase == ENTER_HOUSE) {
        w->venue = venue;
        if (w->teleport) start_exit(g,who);
        else {
            w->phase = EXIT_HOUSE;
            w->doorway = DOOR_TICKS-w->doorway;
            w->left = !w->left;
        }
    } else interrupt(w,STROLL);
}

// Release both halves together, including a friend already waiting indoors.
static void cancel_outing(Game *g)
{
    Outing *job = &g->day.outing;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!outing_busy(&g->day,i)) continue;
        Walker *w = &g->walkers[i];
        w->outing_wait = w->outing_delay = 0;
        turn_back(g,i,outing_defs[job->kind].lot+1);
    }
    job->kind = job->inside = job->ticks = 0;
    g->dirty = true;
}

void walk_step(Game *g, int ticks)
{
    if (ticks <= 0) return;
    bool held = (g->tool != BROWSE && g->tool != ROADS) || (g->panel != NO_PANEL && g->panel != WORK_PANEL &&
                g->panel != PRODUCTION_PANEL && g->panel != PLANT_PANEL && g->panel != UPGRADE_PANEL &&
                g->panel != COUNTER_PANEL && g->panel != COUNTER_EDIT_PANEL &&
                g->panel != SCHOOL_PANEL && g->panel != WORKSHOP_PANEL && g->panel != POLICE_PANEL &&
                g->panel != DESTINATION_PANEL && g->panel != LEASH_PANEL && g->panel != OUTING_PANEL &&
                g->panel != MUSEUM_PANEL && g->panel != COOKOFF_PANEL && g->panel != ALLOWANCE_PANEL &&
                g->panel != CINEMA_PANEL && g->panel != JAIL_PANEL &&
                g->panel != RIDE_PANEL && g->panel != WARDROBE_PANEL);
    for (int tick = 0; tick < ticks; ++tick) {
        if (g->lagoon_walker && !beach_free(g,g->lagoon_walker-1)) g->lagoon_walker = 0;
        if (g->day.lagoon.phase == LAGOON_RETURN)
            stage_lagoon(g,g->day.lagoon.visitor);
        if (!held && g->day.beach.travel == BEACH_APPROACH) beach_crew(g);
        if (!held && g->mode == STORY && g->lagoon_delay > 0 &&
            g->day.lagoon.phase == LAGOON_HOME && day_destination_open(&g->day,LAGOON))
            --g->lagoon_delay;
        if (g->coin.left && !coin_free(g)) g->coin.left = 0;
        rivalry_tick(g,held);
        if (!held && g->encounters.rivals.phase) {
            rival_walk(g,KRABS);
            rival_walk(g,PLANKTON);
        }
        bool spar = day_sparring(&g->day);
        if (spar && !g->walkers[SPONGEBOB].spar_reserved) {
            IndoorJob *job = &g->day.work[SANDY];
            // Recheck crowded plots twice per second. A blocked meeting
            // cannot permanently reserve both residents or strand their rent.
            if (job->ticks % (SIM_HZ/2) == 0) stage_spar(g);
            if (!held && !g->walkers[SPONGEBOB].spar_reserved &&
                job->phase == WORK_SPAR_GOING && ++job->ticks >= TRIP_LIMIT) {
                *job = (IndoorJob){0};
                spar = false;
                g->dirty = true;
                for (int j = 0; j < RESIDENT_COUNT; ++j)
                    if (partner(j) && g->walkers[j].approach < 0)
                        interrupt(&g->walkers[j],STROLL);
            }
        }
        bool mishap = net_mishap(g);
        // Patrick stops to untangle his net, but his target keeps flying.
        if (!held)
            for (int trip = 0; trip < TRIP_COUNT; ++trip) drift(g,trip);
        if (g->encounters.retreat &&
            (!day_present(&g->day,SQUIDWARD) || day_away(&g->day,SQUIDWARD) ||
             day_working(&g->day,SQUIDWARD) || g->day.visits[SQUIDWARD] ||
             enjoying_meal(g,SQUIDWARD) || g->clarinet_left ||
              (g->focus_left > 0 && g->focus_who == SQUIDWARD))) cancel_retreat(g);
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            if (!day_present(&g->day,i)) continue;
            if (i == PATRICK && mishap) continue;
            if (i == SQUIDWARD && g->encounters.retreat) {
                if (!held) retreat_step(g);
                continue;
            }
            Walker *w = &g->walkers[i];
            if (w->build_site && w->build_site != g->day.builder) release_builder(w);
            // Kevin comes out of the bubbles in his yard, even while he's served.
            if (i == KEVIN && w->lifting && w->phase == STROLL && w->doorway < DOOR_TICKS) ++w->doorway;
            if (!spar && partner(i)) {
                w->spar_mark = (Cell){0};
                w->spar_reserved = false;
                w->approach = 0;
            }
            if (g->receiving[i].left) {
                --g->receiving[i].left;
                continue;
            }
            Meal *meal = &g->meals[i];
            if (meal->left > 0) {
                if (!--meal->left) {
                    if (i == SQUIDWARD) g->clarinet_left = CLARINET_TICKS;
                    if (i == MAN_RAY) g->speech |= SPEECH_RAY_FED;
                    if (meal->celebrate) {
                        meal->celebrate = false;
                        g->celebration_left[i] = CELEBRATION_TICKS;
                    }
                }
                continue;
            }
            if (g->celebration_left[i] > 0) {
                --g->celebration_left[i];
                continue;
            }
            if (i == SQUIDWARD && g->clarinet_left > 0) {
                --g->clarinet_left;
                continue;
            }
            if (g->day.visits[i] > 0) {
                if (!--g->day.visits[i]) {
                    start_exit(g,i);
                    g->dirty = true;
                }
                continue;
            }
            const Ride *ride = city_rider(g->city,i);
            if (ride && ride->phase == RIDE_ABOARD) {
                if (!w->ride || w->phase != ENTER_HOUSE) enter_ride(w,ride);
                continue;
            }
            if (!ride && w->ride && w->phase == ENTER_HOUSE) start_exit(g,i);
            if (museum_trip(&g->day,i)) {
                if (w->venue != MUSEUM_LOT+1) enter_venue(g,i,MUSEUM_LOT);
                continue;
            }
            if (g->day.outing.inside & resident_bit(i)) {
                if (!w->at_work) enter_venue(g,i,outing_defs[g->day.outing.kind].lot);
                continue;
            }
            bool critic = i == GENE && critic_busy(&g->day,i);
            // Time away can bring him in from his spot, or on the way to the door
            // even out again.
            if (i == GENE && !w->at_work && (g->day.critic.phase == CRITIC_INSIDE ||
                (g->day.critic.phase > CRITIC_INSIDE && w->venue == -1 && w->phase != EXIT_HOUSE)))
                enter_venue(g,i,-2);
            if (w->at_work) {
                if (day_job(&g->day,i).phase != WORK_INSIDE) start_exit(g,i);
                continue;
            }
            if (w->lifting && w->phase != EXIT_HOUSE) {
                if (g->day.work[i].phase == WORK_OUTSIDE) continue;
                if (i == REG) leave_guard(g);
                else start_exit(g,i);
                continue;
            }
            if (offsite(&g->day,i)) {
                w->offsite = true;
                if (lagoon_busy(&g->day,i)) w->lagoon_guest = true;
                continue;
            }
            if (g->day.beach.travel == BEACH_APPROACH && beach_busy(&g->day,i)) continue;
            if (w->lagoon_guest) {
                stage_lagoon(g,i);
                w->lagoon_guest = w->offsite = false;
                continue;
            }
            if (w->offsite) {
                // Traffic could have occupied either end of the interrupted hop.
                w->offsite = false;
                Cell next = w->elapsed ? w->route[w->remaining-1] : w->cell;
                if (!clear_hop(g,i,w->cell,next)) {
                    w->elapsed = 0;
                    interrupt(w,STROLL);
                    w->cell = exit_cell(g,i);
                    w->position = (Vector2){w->cell.x,w->cell.y};
                }
            }
            if (w->phase == EXIT_HOUSE && w->approach >= 0) {
                doorstep(g,i);
                continue;
            }
            if (critic && !critic_walking(&g->day,i)) continue; // Taking his notes.
            if (spar && partner(i)) {
                if (!held && g->day.work[SANDY].phase == WORK_SPAR_GOING &&
                    g->walkers[SPONGEBOB].spar_reserved) gather(g,i);
                continue;
            }
            if (i == PATRICK && g->day.builder) {
                if (!w->build_site) stage_builder(g);
                if ((!held || ((g->panel == CONSTRUCTION_PANEL || g->panel == RESTAURANT_PANEL) &&
                               g->tool == BROWSE)) &&
                    g->day.builder < 0) {
                    gather(g,i);
                    if (on_mark(w)) {
                        w->build_site = g->day.builder = -g->day.builder;
                        g->dirty = true;
                    }
                }
                continue;
            }
            if (held || (!roaming(g,i) && g->focus_who == i && g->focus_left > 0)) continue;
            // Keep the fractional hop reserved until the last pose finishes.
            if (bot_performance_frame(g,i) >= 0) continue;
            if ((i == KRABS || i == PLANKTON) && g->encounters.rivals.phase) continue;
            if (i == KRABS && g->coin.left) {
                coin_walk(g);
                continue;
            }
            if (ride) {
                visit_ride(g,i,ride);
                continue;
            }
            bool waiting = w->phase == RETURN_HOME && w->rest > 0;
            bool finishing_hop = w->phase == STROLL && w->elapsed;
            int trip = day_trip(&g->day,i);
            if (trip >= 0 && g->day.trips[trip].ticks <= 0) trip = -1;
            bool working = day_working(&g->day,i);
            if (trip < 0 && !working && encounter_holds(g,i)) continue;
            advance(g,i,trip,working);
            // Arrival can start an outdoor job inside advance(). Its new
            // duration is no longer a blocked-commute timer.
            if (trip >= 0 || w->phase == ENTER_HOUSE || finishing_hop || roaming(g,i) ||
                (critic && !critic_walking(&g->day,i))) continue;
            // Only waiting for a way through or working around a blockage
            // uses the budget. A long but clear street can take over 30 s.
            bool blocked = waiting || w->rest || (w->passing && i != PLANKTON && !expanded(g)) ||
                           (w->phase == STROLL && !w->elapsed);
            if (!blocked) {
                w->outing_delay = 0;
                continue;
            }
            if (expanded(g) && w->phase == RETURN_HOME && !outing_busy(&g->day,i))
                ++w->outing_delay;
            if (outing_busy(&g->day,i)) {
                ++w->outing_delay;
                if (++w->outing_wait >= TRIP_LIMIT) cancel_outing(g);
                continue;
            } else if (working) {
                if (!day_work_blocked(&g->day,i)) continue;
                if (contest_member(&g->day,i))
                    turn_back(g,i == NEPTUNE ? SPONGEBOB : NEPTUNE,-1);
                if (allowance_member(&g->day,i))
                    turn_back(g,i == PEARL ? KRABS : PEARL,-1);
                day_work_abandon(&g->day,i);
                w->venue = 0;
            } else if (g->day.visits[i] < 0 && --g->day.visits[i] < -TRIP_LIMIT) {
                g->day.visits[i] = 0;
            } else continue;
            interrupt(w,STROLL);
            g->dirty = true;
        }
        if (!held) gary_step(g);
        if (spar && !held && g->walkers[SPONGEBOB].spar_reserved &&
            g->day.work[SANDY].phase == WORK_SPAR_GOING &&
            !reacting(g,SPONGEBOB) && !enjoying_meal(g,SANDY) &&
            on_mark(&g->walkers[SPONGEBOB]) && on_mark(&g->walkers[SANDY]) &&
            day_spar_begin(&g->day)) {
            stand_on_mark(&g->walkers[SPONGEBOB],SPONGEBOB);
            stand_on_mark(&g->walkers[SANDY],SANDY);
            g->dirty = true;
        }
    }
}
