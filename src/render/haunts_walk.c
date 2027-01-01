/* HEX-304: short outings from the Rib Eye. Guests yield to the layout;
 * nobody has to wait for them, including the cook serving from the panel. */
#include "render/haunts.h"
#include "core/halloween.h"

#include <math.h>
#include <stdlib.h>

static const Cell directions[] = {{1,0},{0,1},{-1,0},{0,-1}};

static bool same(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }

static int distance(Cell a, Cell b) { return abs(a.x-b.x)+abs(a.y-b.y); }

static int roll(HauntStreet *street, int n)
{
    street->random = street->random*1664525u+1013904223u;
    return (int)((street->random >> 8) % (unsigned)n);
}

static int invited(const Game *g)
{
    if (g->mode != STORY || !halloween_guest(&g->day,H_JENKINS_GUEST)) return 0;
    int mask = 0;
    for (int i = 0; i < H_GUESTS; ++i)
        if (halloween_guest(&g->day,i)) mask |= 1 << i;
    return mask;
}

// Jenkins orders at the Krusty Krab before the séance. When its front
// step is blocked he can still stroll on a nearby street.
static Cell first_stop(const Game *g)
{
    Cell shop = g->day.opening[0], best = shop;
    int cost = 1000;
    for (int y = -WALK_RANGE; y <= WALK_RANGE; ++y)
        for (int x = -WALK_RANGE; x <= WALK_RANGE; ++x) {
            Cell c = {shop.x+x,shop.y+y};
            int surface = walk_surface(g,c);
            int score = distance(c,shop)+2*surface;
            if (surface && score < cost) {
                best = c;
                cost = score;
            }
        }
    return best;
}

// The host stands just off the center of the door tile in all four views.
static Haunt host(Object shop, int facing)
{
    static const Vector2 offset[] = {{2,.6f},{.6f,2},{-1,1.4f},{1.4f,-1}};
    Vector2 p = offset[facing];
    return (Haunt){.kind=HAUNT_RUSTY,.x=shop.x+p.x,.y=shop.y+p.y,.left=facing == 0 || facing == 3};
}

// Measure separation in the same isometric plane at every zoom. Do not
// reserve steps in the ordinary traffic planner, even while eating.
static int crowd(const HauntStreet *street, int kind, Cell c)
{
    int cost = 0;
    for (int i = 0; i < H_GUESTS; ++i) {
        const HauntWalk *w = &street->guests[i];
        if (i == kind || !w->pose.opacity) continue;
        if (same(w->to,c) || same(w->from,c)) return -1;
        Vector2 gap = project(c.x-w->pose.x,c.y-w->pose.y);
        if (fabsf(gap.x) < 60 && fabsf(gap.y) < 72) cost += 20;
    }
    return cost;
}

enum { SIDE = 2*WALK_RANGE+1 };

// Flood only the connected neighborhood. If there are fewer spaces than
// invitations, leave the remaining guests to the order panel.
static int landings(const Game *g, Cell door, Cell *queue)
{
    if (!walk_surface(g,door)) return 0;
    bool seen[SIDE][SIDE] = {0};
    seen[WALK_RANGE][WALK_RANGE] = true;
    queue[0] = door;
    int n = 1;
    for (int i = 0; i < n; ++i) {
        for (int d = 0; d < 4; ++d) {
            Cell c = {queue[i].x+directions[d].x,queue[i].y+directions[d].y};
            if (distance(c,door) > WALK_RANGE) continue;
            bool *visited = &seen[c.y-door.y+WALK_RANGE][c.x-door.x+WALK_RANGE];
            if (*visited) continue;
            *visited = true;
            if (walk_surface(g,c)) queue[n++] = c;
        }
    }
    return n;
}

static bool reachable(const Cell *cells, int n, Cell c)
{
    for (int i = 0; i < n; ++i)
        if (same(cells[i],c)) return true;
    return false;
}

static void arrive(Game *g, HauntKind kind, const Cell *cells, int n)
{
    HauntStreet *s = &g->haunts;
    int best = -1, cost = 10000;
    for (int i = 0; i < n; ++i) {
        Cell c = cells[i];
        int near = crowd(s,kind,c);
        if (near < 0) continue;
        int score = near + distance(c,s->door) + 3*walk_surface(g,c) + roll(s,5);
        if (walk_obscured(&g->town,project(c.x,c.y))) score += 12;
        if (score < cost) {
            best = i;
            cost = score;
        }
    }
    if (best < 0) return;
    Cell c = cells[best];
    bool left = c.x-s->door.x > c.y-s->door.y;
    s->guests[kind] = (HauntWalk){
        .pose={.kind=kind,.x=c.x,.y=c.y,.left=left,.opacity=1.f/12},
        .from=c,.to=c,.direction=-1,.rest=roll(s,SIM_HZ)
    };
}

void haunts_refresh(Game *g)
{
    HauntStreet *s = &g->haunts;
    int roster = invited(g);
    if (!roster || s->opened != g->day.season.opened) *s = (HauntStreet){0};
    if (!roster) return;
    if (!s->opened) s->random = g->walk_seed ^ 0x304u;
    s->opened = g->day.season.opened;
    s->invited = roster;
    s->count = 0;
    Haunt rusty = {0};
    if (g->day.season.placed) {
        int site = season_index(&g->day,&g->town);
        if (site < 0) {
            *s = (HauntStreet){0};
            return;
        }
        rusty = host(g->town.objects[site],g->town.flipped[site]);
        s->door = (Cell){(int)roundf(rusty.x),(int)roundf(rusty.y)};
    } else s->door = first_stop(g);
    Cell cells[SIDE*SIDE];
    int n = landings(g,s->door,cells);
    for (int i = 0; i < H_GUESTS; ++i) {
        HauntWalk *w = &s->guests[i];
        if (!(roster & (1 << i)) || !reachable(cells,n,w->from) || !reachable(cells,n,w->to) ||
            (i != HAUNT_RUSTY && g->day.season.placed && (same(w->from,s->door) || same(w->to,s->door))))
            *w = (HauntWalk){0};
    }
    if (n && g->day.season.placed) {
        rusty.opacity = fmaxf(1.f/12,s->guests[HAUNT_RUSTY].pose.opacity);
        s->guests[HAUNT_RUSTY] = (HauntWalk){.pose=rusty,.from=s->door,.to=s->door};
    }
    for (int i = 0; i < H_GUESTS; ++i) {
        if (!(roster & (1 << i))) continue;
        if (i != HAUNT_RUSTY && !s->guests[i].pose.opacity) arrive(g,i,cells,n);
        if (s->guests[i].pose.opacity > 0) s->visible[s->count++] = i;
    }
}

static void choose_step(Game *g, HauntWalk *w)
{
    HauntStreet *s = &g->haunts;
    int best = -1, cost = 10000;
    for (int d = 0; d < 4; ++d) {
        Cell c = {w->from.x+directions[d].x,w->from.y+directions[d].y};
        int radius = distance(c,s->door);
        if (radius > WALK_RANGE) continue;
        int surface = walk_surface(g,c);
        if (!surface) continue;
        int near = crowd(s,w->pose.kind,c);
        if (near < 0) continue;
        int score = 6*surface + near + roll(s,10);
        // Prefer a loop past the door to following a long road out of town.
        if (radius > 5) score += 10*(radius-5);
        if (w->direction == d) score -= 6;
        if (w->direction == (d+2)%4) score += 12;
        if (score < cost) {
            w->to = c;
            best = d;
            cost = score;
        }
    }
    if (best < 0) {
        w->rest = SIM_HZ/2;
        return;
    }
    w->direction = best;
    w->pose.left = directions[best].x < directions[best].y;
}

static void stroll(Game *g, HauntWalk *w)
{
    // Ghost speeds relative to SpongeBob (Units.csv); living visitors use
    // the planted foot or trike pedal cadence of their supplied walk clips.
    static const float ticks[H_GUESTS] = {
        .99f*SIM_HZ,.50f*SIM_HZ,.55f*SIM_HZ,.62f*SIM_HZ,.71f*SIM_HZ,.55f*SIM_HZ,16,15,17.2f
    };
    Haunt *h = &w->pose;
    if (h->meal) {
        if (++h->ticks == haunt_meal_ticks(h->kind,h->meal)) {
            h->meal = HAUNT_NO_MEAL;
            h->ticks = 0;
            w->dish = NO_DISH;
        }
        return;
    }
    if (w->rest) --w->rest;
    else if (same(w->from,w->to)) choose_step(g,w);
    if (same(w->from,w->to)) {
        h->moving = fmaxf(0,h->moving-1.f/12);
        return;
    }
    h->moving = fminf(1,h->moving+1.f/12);
    w->step += 1/ticks[h->kind];
    float t = fminf(1,w->step);
    h->x = w->from.x+t*(w->to.x-w->from.x);
    h->y = w->from.y+t*(w->to.y-w->from.y);
    if (t < 1) return;
    w->step -= 1;
    w->from = w->to;
    if (++w->strides >= 4 && !roll(&g->haunts,3)) {
        w->rest = SIM_HZ+roll(&g->haunts,2*SIM_HZ);
        w->strides = 0;
    }
}

void haunts_step(Game *g)
{
    HauntStreet *s = &g->haunts;
    int roster = invited(g);
    if (roster != s->invited || (roster && s->opened != g->day.season.opened)) haunts_refresh(g);
    for (int i = 0; i < s->count; ++i) {
        HauntWalk *w = &s->guests[s->visible[i]];
        w->pose.opacity = fminf(1,w->pose.opacity+1.f/12);
        if (w->pose.kind != HAUNT_RUSTY) stroll(g,w);
    }
}

bool haunt_serve(Game *g, int guest)
{
    if (g->mode != STORY) return false;
    // The last plate can change the goal and clear both the order and mask.
    HauntDish dish = halloween_dish(&g->day,guest);
    if (!dish || !halloween_serve(&g->day,guest)) return false;
    g->dirty = true;
    HauntWalk *w = &g->haunts.guests[guest];
    if (g->haunts.opened == g->day.season.opened && w->pose.opacity > 0) {
        w->dish = dish;
        w->pose.meal = HAUNT_EATS;
        w->pose.ticks = 0;
        w->pose.moving = 0;
    }
    return true;
}
