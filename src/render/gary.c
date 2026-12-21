#include "game.h"
#include "core/city_route.h"

#include <math.h>

static const Cell dirs[] = {{1,0},{0,1},{-1,0},{0,-1}};

static bool clear(const Game *g, Cell c)
{
    bool open = g->city && g->day.signed_layout ?
        city_owned(g->city,c) && !city_at(g->city,c) && !city_obstacle(g->city,c) :
        day_owned(&g->day,c) && town_at(&g->town,footprints,c) < 0;
    return open && day_clearing(&g->day,c,0) < 0 && day_clearing(&g->day,c,1) < 0;
}

static bool same(Cell a, Cell b)
{
    return a.x == b.x && a.y == b.y;
}

static Cell nearest(Vector2 p)
{
    return (Cell){(int)roundf(p.x),(int)roundf(p.y)};
}

static float gap(Vector2 p, Cell c)
{
    return hypotf(p.x-c.x,p.y-c.y);
}

static void glide(GaryState *s, float step)
{
    float dx = s->target.x-s->position.x, dy = s->target.y-s->position.y;
    float distance = hypotf(dx,dy);
    if (distance == 0 || step <= 0) return;
    s->moving = true;
    s->left = dx < dy;
    if (distance <= step) s->position = (Vector2){s->target.x,s->target.y};
    else {
        s->position.x += step*dx/distance;
        s->position.y += step*dy/distance;
    }
}

// Only the two cells along the actual door-facing edge are exits. Prefer
// the one nearest the illustrated door; never emerge across a sealed wall.
static bool stair(const Game *g, Cell *out)
{
    Cell home = g->day.lots[PINEAPPLE_LOT];
    int facing = day_lot_facing(&g->day,PINEAPPLE_LOT);
    int edge = facing & 2 ? -1 : 2;
    for (int i = 0; i < 2; ++i) {
        int side = facing & 2 ? i : 1-i;
        Cell c = {home.x+(facing & 1 ? side : edge),home.y+(facing & 1 ? edge : side)};
        if (clear(g,c)) {
            *out = c;
            return true;
        }
    }
    return false;
}

static bool has_step(const Walker *w)
{
    return w->remaining > 0 && w->remaining <= TOWN_SIZE*TOWN_SIZE;
}

static bool busy(const Game *g, Cell c)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!resident_available(g,i)) continue;
        const Walker *w = &g->walkers[i];
        if (gap(w->position,c) < .95f ||
            (w->elapsed && has_step(w) && same(w->route[w->remaining-1],c)))
            return true;
    }
    return false;
}

// Center the short outing on its starting stair, even across a parcel seam.
// Only a return in a classic town uses the whole original grid.
static bool visit(const GaryState *s, Cell c, bool seen[][TOWN_SIZE])
{
    if (!s->returning) {
        c.x = c.x-s->target.x+GARY_RANGE;
        c.y = c.y-s->target.y+GARY_RANGE;
    }
    if (!town_inside(c) || seen[c.y][c.x]) return false;
    seen[c.y][c.x] = true;
    return true;
}

// Outings fit in a tiny stack. On the way home, even after a relocation
// or a long leash walk, retain just the first step to the live entrance.
static bool route(Game *g, Cell entry)
{
    GaryState *s = &g->gary;
    if (s->returning && g->city && g->day.signed_layout) {
        CityRoute path = city_route_cell(g->city,s->target,entry);
        bool found = path.status == CITY_ROUTE_ENTRANCE && path.count && clear(g,path.hops[0]);
        if (found) s->target = path.hops[0];
        city_route_free(&path);
        return found;
    }

    typedef struct { Cell cell; int parent, steps; } Stop;
    Stop queue[TOWN_SIZE*TOWN_SIZE];
    bool seen[TOWN_SIZE][TOWN_SIZE] = {0};
    if (!visit(s,s->target,seen)) return false;
    queue[0] = (Stop){.cell=s->target};
    int count = 1, goal = 0, best = -1;
    for (int i = 0; i < count; ++i) {
        Stop from = queue[i];
        if (!s->returning && from.steps == GARY_RANGE) continue;
        for (int j = 0; j < 4; ++j) {
            Cell c = {from.cell.x+dirs[j].x,from.cell.y+dirs[j].y};
            if (!visit(s,c,seen) || !clear(g,c)) continue;
            int at = count++;
            queue[at] = (Stop){c,i,from.steps+1};
            if (s->returning) {
                if (!same(c,entry)) continue;
                while (queue[at].parent) at = queue[at].parent;
                s->target = queue[at].cell;
                return true;
            }
            if (busy(g,c)) continue;
            s->random = s->random*1664525u+1013904223u;
            int score = (int)(s->random >> 25) + 22*from.steps;
            if (!walk_obscured(&g->town,project(c.x,c.y))) score += 256;
            if (score > best) {
                goal = at;
                best = score;
            }
        }
    }
    if (!goal) return false;
    for (; goal; goal = queue[goal].parent) s->route[s->remaining++] = queue[goal].cell;
    return true;
}

static bool on_leash(const Game *g)
{
    return g->day.leash.ticks > 0 && g->day.leash.kind == LEASH_GARY;
}

static void join(Game *g)
{
    const Walker *w = &g->walkers[SPONGEBOB];
    Cell start = w->cell;
    float best = -1;
    for (int j = 0; j < 4; ++j) {
        Cell c = {w->cell.x+dirs[j].x,w->cell.y+dirs[j].y};
        if (!clear(g,c) || (has_step(w) && same(c,w->route[w->remaining-1]))) continue;
        float score = gap(w->position,c) + !busy(g,c);
        if (score > best) {
            start = c;
            best = score;
        }
    }
    GaryState *s = &g->gary;
    s->visible = s->leashed = true;
    s->searching = s->returning = false;
    s->remaining = s->rest = 0;
    s->target = w->cell;
    s->position = (Vector2){start.x,start.y};
    s->left = w->cell.x-start.x < w->cell.y-start.y;
    glide(s,gap(w->position,w->cell));
}

// On a new outing, carry Gary to the start in a bubble. A loaded walk
// already has its participants together and needs no entrance animation.
void gary_join_walk(Game *g)
{
    GaryState *s = &g->gary;
    Cell home = g->day.lots[PINEAPPLE_LOT];
    s->departure = s->visible ? s->position : (Vector2){home.x+.5f,home.y+.5f};
    bool inside = !s->visible;
    join(g);
    float distance = hypotf(s->position.x-s->departure.x,s->position.y-s->departure.y);
    s->transfer = inside || distance > .15f ? GARY_TRANSFER : 0;
    s->moving = false;
}

// Bob's last footfall is the breadcrumb. He never starts a second hop
// until Gary has rounded the previous corner. At a turn let him get closer.
bool gary_wait(const Game *g)
{
    const Walker *w = &g->walkers[SPONGEBOB];
    const GaryState *s = &g->gary;
    if (on_leash(g) && s->transfer) return true;
    if (!on_leash(g) || !s->leashed || !has_step(w) || w->elapsed) return false;
    if (!same(s->target,w->cell)) return true;
    Cell next = w->route[w->remaining-1];
    float dx = w->cell.x-s->position.x, dy = w->cell.y-s->position.y;
    return dx*(next.x-w->cell.x)+dy*(next.y-w->cell.y) <= 0 && hypotf(dx,dy) > .8f;
}

static void follow(Game *g)
{
    GaryState *s = &g->gary;
    const Walker *w = &g->walkers[SPONGEBOB];
    if (!s->leashed) join(g);
    float distance = gap(s->position,s->target)+gap(w->position,s->target);
    float slack = gary_wait(g) ? .78f : 1.f;
    if (distance > slack+.001f) glide(s,fminf(1.2f/GARY_PACE,distance-slack));
    if (gap(s->position,s->target) == 0) s->target = w->cell;
}

void gary_reset(Game *g)
{
    GaryState *s = &g->gary;
    *s = (GaryState){.random=g->walk_seed,.search_delay=30*SIM_HZ};
    if (g->mode != STORY || !day_built(&g->day,PINEAPPLE_LOT)) return;
    if (on_leash(g)) join(g);
    else if (stair(g,&s->target)) {
        s->visible = true;
        s->position = (Vector2){s->target.x,s->target.y};
    }
}

void gary_layout_changed(Game *g)
{
    GaryState *s = &g->gary;
    if (!s->visible || !day_built(&g->day,PINEAPPLE_LOT) ||
        !clear(g,nearest(s->position)) || !clear(g,s->target)) {
        gary_reset(g);
    } else if (on_leash(g)) {
        if (!s->leashed || gap(g->walkers[SPONGEBOB].position,s->target) > 1)
            join(g);
    } else {
        s->searching = false;
        s->returning = true;
        s->remaining = s->rest = 0;
    }
}

void gary_greet(Game *g)
{
    GaryState *s = &g->gary;
    if (!s->visible) return;
    g->cue = CUE_MEOW;
    s->reaction = SIM_HZ;
    if (s->searching) {
        s->searching = false;
        s->rest = 0;
    }
}

bool gary_search_start(Game *g)
{
    GaryState *s = &g->gary;
    if (g->mode != STORY || !day_built(&g->day,PINEAPPLE_LOT) || !s->visible ||
        s->search_delay || s->searching || s->reaction || s->transfer ||
        s->leashed || g->day.leash.ticks) return false;

    Cell here = nearest(s->position), entry;
    if (!stair(g,&entry) || same(here,entry) || !clear(g,here) || busy(g,here) ||
        walk_obscured(&g->town,project(s->position.x,s->position.y))) return false;

    // Pause in place, then finish the current step before routing home.
    s->moving = false;
    s->remaining = 0;
    s->returning = s->searching = true;
    s->rest = 15*SIM_HZ;
    s->search_delay = 120*SIM_HZ;
    return true;
}

void gary_step(Game *g)
{
    if (g->mode != STORY || !day_built(&g->day,PINEAPPLE_LOT)) return;
    GaryState *s = &g->gary;
    s->moving = false;
    if (s->reaction) --s->reaction;
    if (on_leash(g)) {
        if (s->transfer) {
            --s->transfer;
            return;
        }
        follow(g);
        // A single isometric tile is narrower than Gary and SpongeBob
        // together. Slide to the outer shoulder as they fall into step.
        Vector2 lead = g->walkers[SPONGEBOB].position;
        float side = project(s->position.x-lead.x,s->position.y-lead.y).x;
        float target = fmaxf(-19,fminf(19,side*.65f));
        s->shoulder += fmaxf(-2,fminf(2,target-s->shoulder));
        return;
    }
    s->shoulder += fmaxf(-1,fminf(1,-s->shoulder));
    if (s->leashed) {
        s->transfer = 0;
        s->leashed = false;
        s->returning = true;
    }
    if (s->search_delay) --s->search_delay;
    if (s->searching && g->day.leash.ticks > 0) {
        s->searching = false;
        s->rest = 0;
    }
    if (s->reaction) return;
    if (s->rest && --s->rest) return;
    s->searching = false;
    Cell entry;
    if (!stair(g,&entry)) {
        s->visible = false;
        s->rest = SIM_HZ;
        return;
    }
    if (!s->visible) {
        s->visible = true;
        s->returning = false;
        s->target = entry;
        s->position = (Vector2){entry.x,entry.y};
        s->remaining = 0;
    }
    if (gap(s->position,s->target) == 0) {
        if (s->returning) {
            if (same(s->target,entry) || !route(g,entry)) {
                s->visible = false;
                s->rest = 4*SIM_HZ;
                return;
            }
        } else {
            if (!s->remaining && same(s->target,entry)) route(g,entry);
            if (!s->remaining) {
                s->returning = true;
                s->rest = 2*SIM_HZ;
                return;
            }
            s->target = s->route[--s->remaining];
        }
    }
    glide(s,1.f/(2*SIM_HZ));
}
