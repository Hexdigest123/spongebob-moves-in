/* HEX-790. The saved job owns the clock. The street owns the walk, the
 * choice of throwing places and the two ends of each doorway animation. */
#include "game.h"
#include "core/boardwalk.h"
#include "core/city_route.h"
#include "core/season.h"
#include "core/snow.h"

#include <math.h>
#include <stdlib.h>

enum { RADIUS = 9, RETRY = SIM_HZ/2, PUFF_TICKS = 2*DOOR_TICKS, RUN = 6, WALK = 16 };

static bool same(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }

static bool ground(const Game *g, Cell c)
{
    if (day_clearing(&g->day,c,0) >= 0 || day_clearing(&g->day,c,1) >= 0) return false;
    if (g->city) return city_owned(g->city,c) && !city_at(g->city,c) && !city_obstacle(g->city,c);
    return day_owned(&g->day,c) && town_at(&g->town,footprints,c) < 0;
}

static bool near(Cell a, Cell b)
{
    Vector2 d = project((float)a.x-b.x,(float)a.y-b.y);
    return fabsf(d.x) < 80 && fabsf(d.y) < 96;
}

// Only the snow walkers reserve their eventual marks against each other.
// Ordinary traffic owns both ends of a stride, but no future stops.
static bool vacant(const Game *g, int who, Cell c, bool space)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        const Walker *w = &g->walkers[i];
        if (who == i || !day_present(&g->day,i) || w->snow.inside || w->offsite) continue;
        if (w->snow.reserved && (space ? near(c,w->snow.mark) : same(c,w->snow.mark))) return false;
        if (same(c,w->cell) || (w->elapsed && same(c,w->route[w->remaining-1]))) return false;
        if (space && near(c,w->cell)) return false;
        if ((w->spar_reserved && near(c,w->spar_mark)) || (w->build_site && near(c,w->build_mark)))
            return false;
    }
    return true;
}

// One flood per walker scores all nearby candidates. Farther addresses
// and detours outside this window use the City's exact-cell route.
typedef struct {
    Cell origin;
    int parent[TOWN_SIZE*TOWN_SIZE], distance[TOWN_SIZE*TOWN_SIZE];
} Paths;

static int slot(const Paths *p, Cell c)
{
    unsigned x = (unsigned)c.x-p->origin.x, y = (unsigned)c.y-p->origin.y;
    return x < TOWN_SIZE && y < TOWN_SIZE ? (int)(y*TOWN_SIZE+x) : -1;
}

static Cell point(const Paths *p, int i)
{
    return (Cell){p->origin.x+i%TOWN_SIZE,p->origin.y+i/TOWN_SIZE};
}

static void paths(const Game *g, Cell start, Paths *p)
{
    static const Cell dirs[] = {{1,0},{0,1},{-1,0},{0,-1}};
    p->origin = street_layout(g) ? (Cell){start.x-TOWN_SIZE/2,start.y-TOWN_SIZE/2} : (Cell){0};
    int queue[TOWN_SIZE*TOWN_SIZE], n = slot(p,start);
    for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i) p->distance[i] = -1;
    if (n < 0) return;
    queue[0] = n;
    p->distance[n] = 0;
    for (int i = 0, count = 1; i < count; ++i) {
        Cell c = point(p,queue[i]);
        for (int j = 0; j < 4; ++j) {
            Cell b = {c.x+dirs[j].x,c.y+dirs[j].y};
            int k = slot(p,b);
            if (k < 0 || p->distance[k] >= 0 || !ground(g,b)) continue;
            p->parent[k] = queue[i];
            p->distance[k] = p->distance[queue[i]]+1;
            queue[count++] = k;
        }
    }
}

static float cost(const Game *g, const Paths *p, int who, Cell c, bool outdoor)
{
    if (!ground(g,c) || !vacant(g,who,c,outdoor)) return INFINITY;
    int i = slot(p,c);
    bool local = i >= 0 && p->distance[i] >= 0;
    if (outdoor && !local && !street_layout(g)) return INFINITY;
    float score = local ? p->distance[i]*42 : 100000;
    if (outdoor) {
        Vector2 feet = project(c.x,c.y);
        if (walk_obscured(&g->town,feet)) score += 18000;
        // A small thrower can disappear against another house on the way up.
        feet.y -= who == PLANKTON ? 96 : 64;
        if (walk_obscured(&g->town,feet)) score += 7200;
        if (who == PLANKTON) {
            feet.x -= 24;
            bool left = walk_obscured(&g->town,feet);
            feet.x += 48;
            if (left || walk_obscured(&g->town,feet)) score += 3600;
        }
        // Avoid standing in a one-tile passage for the duration of a fight.
        int exits = ground(g,(Cell){c.x+1,c.y})+ground(g,(Cell){c.x-1,c.y})+
                    ground(g,(Cell){c.x,c.y+1})+ground(g,(Cell){c.x,c.y-1});
        if (!exits) return INFINITY;
        if (exits < 3) score += 6000;
        // Leave paving free when an equally good shoulder is available.
        if (g->city ? city_street(g->city,c) : g->town.paths[c.y][c.x]) score += 320;
    }
    return score;
}

typedef struct { Cell cell; float score; } Spot;
typedef struct { Spot options[(2*RADIUS+1)*(2*RADIUS+1)]; int count; } Spots;

// A failed City search has already found every tile this walker can reach.
// Drop all the disconnected candidates together before trying another angle.
static void keep_reachable(const CitySearch *visited, size_t count, void *context)
{
    (void)count;
    Spots *spots = context;
    int n = 0;
    for (int i = 0; i < spots->count; ++i)
        if (city_route_visited(visited,spots->options[i].cell))
            spots->options[n++] = spots->options[i];
    spots->count = n;
}

static bool reserve(Game *g, int who, const Paths *p, Cell c, Spots *spots)
{
    Walker *w = &g->walkers[who];
    w->remaining = w->passing = 0;
    int i = slot(p,c);
    if (i >= 0 && p->distance[i] >= 0) {
        for (; p->distance[i]; i = p->parent[i]) w->route[w->remaining++] = point(p,i);
    } else if (g->city) {
        CityRoute r = city_route_cell_probe(g->city,w->cell,c,keep_reachable,spots);
        // A transfer can shorten a real route. Don't stage a fight on an
        // island cut off by buildings, even on a distant parcel.
        if (r.status != CITY_ROUTE_ENTRANCE && (w->snow.leg == PELT || w->snow.leg == DUEL)) {
            if (r.status != CITY_ROUTE_BLOCKED) spots->count = 0;
            city_route_free(&r);
            return false;
        }
        // Even a very long trip only walks its first three seconds.
        size_t n = r.count < SNOW_TRAVEL ? r.count : SNOW_TRAVEL;
        for (size_t j = 0; j < n; ++j) w->route[w->remaining++] = r.hops[n-j-1];
        city_route_free(&r);
    }
    w->snow.mark = c;
    w->snow.reserved = true;
    return true;
}

static bool choose_mark(Game *g, int who)
{
    Walker *w = &g->walkers[who];
    SnowWalk *s = &w->snow;
    Paths p;
    paths(g,w->cell,&p);
    bool pelt = s->leg == PELT;
    Vector2 door = building_door(s->site,s->facing);
    Spots spots;
    spots.count = 0;
    float nearest = INFINITY;
    for (int y = -RADIUS; y <= RADIUS; ++y)
        for (int x = -RADIUS; x <= RADIUS; ++x) {
            Cell c = {s->site.x+x,s->site.y+y};
            float dx = c.x-door.x, dy = c.y-door.y;
            float score = pelt ? snow_spot_cost(g,s->site.kind,c) : (dx*dx+dy*dy)*2000;
            if (score >= nearest) continue;
            score += cost(g,&p,who,c,pelt);
            if (!isfinite(score)) continue;
            spots.options[spots.count++] = (Spot){c,score};
            if (!pelt) nearest = score;
        }
    // At most one failed probe; the second choice is known to be reachable.
    while (spots.count) {
        Spot best = spots.options[0];
        for (int i = 1; i < spots.count; ++i)
            if (spots.options[i].score < best.score) best = spots.options[i];
        if (reserve(g,who,&p,best.cell,&spots)) return true;
    }
    return false;
}

// Pick both ends together. Neither may start a throw while the other
// is approaching or picking a new mark after a street edit.
static bool choose_pair(Game *g, int a, int b)
{
    Paths first, second;
    Cell start = g->walkers[a].cell, end = g->walkers[b].cell;
    paths(g,start,&first);
    paths(g,end,&second);
    Spots first_marks, second_marks;
    first_marks.count = second_marks.count = 0;
    for (int y = -RADIUS; y <= RADIUS; ++y)
        for (int x = -RADIUS; x <= RADIUS; ++x) {
            Cell c = {start.x+x,start.y+y};
            float left = cost(g,&first,a,c,true), right = cost(g,&second,b,c,true);
            if (isfinite(left)) first_marks.options[first_marks.count++] = (Spot){c,left};
            if (isfinite(right)) second_marks.options[second_marks.count++] = (Spot){c,right};
        }
    while (first_marks.count && second_marks.count) {
        float best = INFINITY;
        Cell one = {0}, two = {0};
        for (int i = 0; i < first_marks.count; ++i)
            for (int j = 0; j < second_marks.count; ++j) {
                Spot x = first_marks.options[i], y = second_marks.options[j];
                float score = x.score+y.score;
                if (score >= best) continue;
                score += snow_fight_cost(x.cell,y.cell);
                if (score < best) {
                    best = score;
                    one = x.cell;
                    two = y.cell;
                }
            }
        if (!isfinite(best)) return false;
        if (!reserve(g,a,&first,one,&first_marks)) continue;
        if (reserve(g,b,&second,two,&second_marks)) return true;
        g->walkers[a].snow.reserved = false;
        g->walkers[a].remaining = 0;
    }
    return false;
}

static void stop(Walker *w)
{
    if (w->elapsed) w->route[0] = w->route[w->remaining-1];
    w->remaining = w->elapsed ? 1 : 0;
    w->rest = w->passing = w->doorway = w->approach = w->venue = 0;
    w->outing_wait = w->outing_delay = 0;
    w->more_hops = w->sign_route = w->teleport = w->at_work = false;
    w->phase = STROLL;
    if (!w->elapsed) w->position = (Vector2){w->cell.x,w->cell.y};
    w->snow = (SnowWalk){0};
}

static void land(Walker *w)
{
    w->cell = w->snow.mark;
    w->position = (Vector2){w->cell.x,w->cell.y};
    w->remaining = w->elapsed = w->passing = 0;
    w->phase = STROLL;
    w->uphill = false;
}

static void doorway(Walker *w, Vector2 door, bool entering)
{
    w->phase = entering ? ENTER_HOUSE : EXIT_HOUSE;
    float t = (float)++w->doorway/DOOR_TICKS;
    if (!entering) t = 1-t;
    w->position = (Vector2){w->cell.x+t*(door.x-w->cell.x),w->cell.y+t*(door.y-w->cell.y)};
    w->left = (door.x-w->cell.x < door.y-w->cell.y) == entering;
    if (w->doorway == DOOR_TICKS) {
        w->at_work = w->snow.inside = entering;
        if (!entering) {
            w->phase = STROLL;
            w->doorway = 0;
        }
    }
}

// People may have crossed or built on the old doorstep during an indoor
// job. Use a fresh landing, including when leaving a shared Fort.
static void exit_near(Game *g, int who, Vector2 entrance)
{
    Walker *w = &g->walkers[who];
    Cell land = g->neighbors[who];
    float best = INFINITY;
    for (int y = -RADIUS; y <= RADIUS; ++y)
        for (int x = -RADIUS; x <= RADIUS; ++x) {
            Cell c = {(int)roundf(entrance.x)+x,(int)roundf(entrance.y)+y};
            float cost = hypotf(entrance.x-c.x,entrance.y-c.y);
            if (cost < best && ground(g,c) && vacant(g,who,c,false)) {
                best = cost;
                land = c;
            }
        }
    w->cell = land;
    w->position = w->snow.exit = entrance;
    w->phase = EXIT_HOUSE;
    w->doorway = 0;
}

// Keep a real walk for short trips. For a route too long for the saved
// leg, or a persistent jam, finish with the same puff used at a sparring site.
static bool travel(Game *g, int who, int left)
{
    Walker *w = &g->walkers[who];
    SnowWalk *s = &w->snow;
    if (!s->transfer && !w->elapsed && same(w->cell,s->mark)) {
        land(w);
        return true;
    }
    if (!s->transfer && !w->elapsed &&
        (s->waited >= SIM_HZ || !w->remaining ||
         (left <= PUFF_TICKS+RUN && (s->waited || left < RUN*w->remaining)))) {
        s->transfer = PUFF_TICKS;
        w->phase = EXIT_HOUSE;
        w->teleport = true;
        w->remaining = 0;
    }
    if (s->transfer) {
        w->doorway = abs(--s->transfer-DOOR_TICKS);
        if (!w->doorway) {
            if (!ground(g,s->mark) || !vacant(g,who,s->mark,false)) {
                stop(w);
                return false;
            }
            land(w);
            w->phase = EXIT_HOUSE;
        }
        if (!s->transfer) {
            w->doorway = 0;
            w->teleport = false;
            w->phase = STROLL;
        }
        return !s->transfer;
    }
    int duration = w->remaining ? left/w->remaining : WALK;
    if (duration < RUN) duration = RUN;
    if (duration > WALK) duration = WALK;
    if (snow_stride(g,who,duration)) s->waited = 0;
    else ++s->waited;
    return false;
}

// animate_steps precedes day_advance_meal. Read the job as of this tick
// within the frame, without running production, credit or cooldowns here.
static SnowLeg leg(const FirstDay *d, int who, int offset, int *left, int *rival)
{
    IndoorJob job = snow_job(d,who);
    if (job.phase == WORK_IDLE || job.phase == WORK_READY) return NO_SNOW_WALK;
    *rival = snow_partner(d,who);
    if (*rival >= 0) {
        *left = job.ticks-offset;
        return *left > 0 ? DUEL : NO_SNOW_WALK;
    }
    const SnowHand *h = snow_hand(d,who);
    if (!h) return NO_SNOW_WALK;
    *left = h->travel-offset;
    if (h->ticks && *left > -h->ticks)
        return snow_task(d,who)->indoors ? VISIT_FORT_OR_SHOP : PELT;
    if (h->ticks) *left += h->ticks+SNOW_TRAVEL;
    return *left > 0 ? WALK_BACK : NO_SNOW_WALK;
}

static bool prepare(Game *g, int who, int offset, int *left, bool resume)
{
    Walker *w = &g->walkers[who];
    SnowWalk *s = &w->snow;
    int rival = -1;
    SnowLeg next = leg(&g->day,who,offset,left,&rival);
    if (!next) {
        if (!s->leg) return false;
        // Storing the Fort withdraws unfinished assignments immediately.
        // Give the freed walker a trip home, interruptible by any new job.
        if (s->leg != WALK_BACK && s->site.kind == FORT_SQUIDWARD && !snow_hand(&g->day,who))
            s->recall = SNOW_TRAVEL;
        if (!s->recall || !day_idle(&g->day,who)) {
            if (s->inside) exit_near(g,who,w->position);
            stop(w);
            return false;
        }
        next = WALK_BACK;
        *left = s->recall--;
    }
    int index = next == WALK_BACK ? day_lot_index(&g->day,day_home_lot(who)) :
                next == DUEL ? -1 : snow_target(&g->day,&g->town,who);
    if (next != DUEL && (index < 0 || index >= g->town.count)) {
        if (s->leg) stop(w);
        return true;
    }
    Object site = index < 0 ? (Object){0} : g->town.objects[index];
    int facing = index < 0 ? 0 : g->town.flipped[index];
    if (next != s->leg || site.kind != s->site.kind || site.x != s->site.x || site.y != s->site.y ||
        facing != s->facing || rival != s->rival || (s->inside && *left > 0)) {
        int recall = next == WALK_BACK ? s->recall : 0;
        bool leave = s->inside;
        Vector2 entrance = w->position;
        stop(w);
        w->offsite = w->lagoon_guest = w->lifting = w->spar_reserved = false;
        w->sign_wait = w->build_site = 0;
        *s = (SnowWalk){.leg=next,.site=site,.facing=facing,.rival=rival,.recall=recall};
        if (leave) exit_near(g,who,entrance);
    }
    if (next == VISIT_FORT_OR_SHOP && *left <= 0) {
        w->position = building_door(site,facing);
        w->phase = ENTER_HOUSE;
        w->doorway = DOOR_TICKS;
        w->at_work = s->inside = true;
        w->teleport = false;
        s->transfer = 0;
        w->elapsed = w->remaining = 0;
        s->reserved = false;
    } else if (resume && next == WALK_BACK && *left > DOOR_TICKS+PUFF_TICKS) {
        // A late save has no time to replay an exit and a long transfer.
        // In that case keep the home-side landing set by walk_reset.
        int from = snow_target(&g->day,&g->town,who);
        if (from >= 0) {
            SnowWalk back = *s;
            bool inside = snow_task(&g->day,who)->indoors;
            s->leg = inside ? VISIT_FORT_OR_SHOP : PELT;
            s->site = g->town.objects[from];
            s->facing = g->town.flipped[from];
            Vector2 door = building_door(s->site,s->facing);
            if (!inside && choose_mark(g,who)) land(w);
            *s = back;
            if (inside) exit_near(g,who,door);
        }
    }
    return true;
}

static bool move_one(Game *g, int who, int left, bool resume)
{
    Walker *w = &g->walkers[who];
    SnowWalk *s = &w->snow;
    if (!s->leg || s->inside) return false;
    bool indoor = s->leg == VISIT_FORT_OR_SHOP;
    if (w->phase == EXIT_HOUSE && !s->transfer) {
        if (!resume) doorway(w,s->exit,false);
        return false;
    }
    if (!s->reserved) {
        if (w->elapsed) {
            if (!resume) snow_stride(g,who,WALK);
            return false;
        }
        if (s->retry) {
            --s->retry;
            return false;
        }
        if (s->leg == DUEL) {
            Walker *b = &g->walkers[s->rival];
            if (b->snow.leg != DUEL || b->elapsed || b->snow.retry || b->snow.reserved) return false;
            if (!choose_pair(g,who,s->rival)) {
                s->retry = RETRY-1;
                return false;
            }
        } else if (!choose_mark(g,who)) {
            s->retry = RETRY-1;
            return false;
        }
    }
    if (resume && (left <= 0 || (s->leg == DUEL && left <= SNOW_FIGHT_TICKS-SNOW_TRAVEL) ||
                   (s->leg == WALK_BACK && left <= DOOR_TICKS+PUFF_TICKS))) land(w);
    if (resume) return false;
    if (indoor && left <= DOOR_TICKS) {
        if (w->phase != ENTER_HOUSE) {
            if (!vacant(g,who,s->mark,false) || !ground(g,s->mark)) {
                s->reserved = false;
                return false;
            }
            land(w);
            s->transfer = w->doorway = 0;
            w->teleport = false;
        }
        doorway(w,building_door(s->site,s->facing),true);
        return false;
    }
    int budget = s->leg == DUEL ? left-(SNOW_FIGHT_TICKS-SNOW_TRAVEL) : left;
    if (!travel(g,who,budget-(indoor ? DOOR_TICKS : 0))) return false;
    return s->leg == DUEL || (s->leg == PELT && left <= 0);
}

void snow_walk(Game *g, int offset, bool resume, bool busy[RESIDENT_COUNT])
{
    if (g->mode != STORY || !g->day.snow.step) return;
    g->winter.snow = g->day.season.id == SEASON_WINTER && season_running(&g->day);
    bool ready[RESIDENT_COUNT] = {0};
    int left[RESIDENT_COUNT] = {0};
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (!snow_thrower(who)) continue;
        g->snowballs.throwers[who].aim = NO_AIM;
        if (!g->winter.snow) g->snowballs.throwers[who].ball = (Snowball){0};
        if (reacting(g,who) || (who == SQUIDWARD && g->clarinet_left)) continue;
        busy[who] = prepare(g,who,offset,&left[who],resume);
        // The last tick of a batched frame can project past pickup time
        // while day_job still reports work. Don't enter the ordinary commute.
        if (!busy[who] && offset && snow_job(&g->day,who).ticks) busy[who] = true;
    }
    // Both reservations are discarded if either endpoint becomes unsafe.
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        SnowWalk *s = &g->walkers[i].snow;
        if (!s->reserved) continue;
        if (!ground(g,s->mark) || (s->leg == DUEL && !g->walkers[s->rival].snow.reserved)) {
            if (s->leg == DUEL) stop(&g->walkers[s->rival]);
            stop(&g->walkers[i]);
        }
    }
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!busy[i]) continue;
        Walker *w = &g->walkers[i];
        if (!resume) w->breath = fmodf(w->breath+(2.4f+.2f*i)/SIM_HZ,2*PI);
        ready[i] = move_one(g,i,left[i],resume);
    }
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!ready[i]) continue;
        SnowWalk *s = &g->walkers[i].snow;
        Thrower *t = &g->snowballs.throwers[i];
        if (s->leg == PELT) {
            t->aim = AT_HOUSE;
            t->target = s->site.kind;
        } else if (s->leg == DUEL && ready[s->rival]) {
            t->aim = AT_RIVAL;
            t->target = s->rival;
        }
    }
}
