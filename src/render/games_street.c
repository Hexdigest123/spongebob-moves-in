/* Bikini Bottom Games (HEX-309). No timers in FirstDay depend on these
 * visits. The walkers can leave at any point, including halfway to a bite. */
#include "render/games_street.h"
#include "core/games.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

enum { TASTE = MEAL_TICKS+30 };

void games_street_clear(Game *g)
{
    memset(g->games_street,0,sizeof g->games_street);
}

static bool available(const Game *g, int who)
{
    const Walker *w = &g->walkers[who];
    return resident_available(g,who) && w->phase == STROLL && !w->offsite && !w->at_work &&
           !w->lagoon_guest && !w->sign_route && !w->arriving && !w->spar_reserved && !w->build_site &&
           !w->more_hops && !w->passing && !w->lifting && !w->approach &&
           !g->day.visits[who] && !day_working(&g->day,who) && !day_job(&g->day,who).phase &&
           day_trip(&g->day,who) < 0 && g->lagoon_walker != who+1 &&
           !reacting(g,who) && !encounter_holds(g,who) &&
           !(who == SPONGEBOB && g->day.leash.kind) && !(who == PLANKTON && g->day.lab_ticks) &&
           !(who == KRABS && g->coin.left) &&
           !(who == SQUIDWARD && (g->clarinet_left || g->encounters.retreat)) &&
           !(g->focus_left > 0 && g->focus_who == who);
}

// Do not retain a Town index across a layout change. Trophy storage,
// moving the shop and rebuilding the Town can all reorder the array.
static int venue(const Game *g, bool diner)
{
    if (g->mode != STORY || (!games_cans(&g->day) && !g->day.games.filling)) return -1;
    int shop = -1;
    for (int i = 0; i < g->town.count; ++i) {
        if (i == g->moving) continue;
        int kind = g->town.objects[i].kind;
        if (kind == FULL_OF_HEALTH) shop = i;
        if (!diner && kind == COLISEUM) return i;
    }
    return shop;
}

static bool same(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }

static int64_t distance(Cell a, Cell b)
{
    return llabs((int64_t)a.x-b.x)+llabs((int64_t)a.y-b.y);
}

static bool near_mark(Cell a, Cell b, int width)
{
    int64_t x = (int64_t)a.x-b.x, y = (int64_t)a.y-b.y;
    return llabs(x-y) < width && llabs(x+y) < 6;
}

// Leave space for the next few steps of through traffic. Never reserve a
// tile in the ordinary planner or put a stop on a civilian's next step.
static bool traffic(const Game *g, int who, Cell c)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (i == who || g->games_street[i].phase || !day_present(&g->day,i)) continue;
        const Walker *w = &g->walkers[i];
        for (int n = 1; n <= 4 && n <= w->remaining; ++n)
            if (near_mark(c,w->route[w->remaining-n],2)) return true;
    }
    for (size_t i = 0; i < city_home_count(g->city); ++i) {
        const CityHome *h = city_home(g->city,i);
        if (h->phase == HOUSE_SITE || h->phase == HOUSE_INSIDE) continue;
        if (near_mark(c,h->cell,2) || (h->elapsed && near_mark(c,h->next,2))) return true;
    }
    return false;
}

static bool room(const Game *g, int who, Cell c)
{
    if (walk_obscured(&g->town,project(c.x,c.y)) || traffic(g,who,c)) return false;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        const GamesVisit *other = &g->games_street[i];
        // Allow for the cartwheel and outstretched claws, not just feet.
        if (i != who && other->phase && near_mark(c,other->mark,3)) return false;
    }
    return true;
}

// Stand either side of the door. The second row bends around the two
// ends so the silhouettes are separated in projection, too. On the last
// day the middle belongs to the winner instead of the judge.
typedef struct { Cell cell; int cost; } Mark;

static bool offset(Cell from, Cell delta, Cell *to)
{
    int64_t x = (int64_t)from.x+delta.x, y = (int64_t)from.y+delta.y;
    if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX) return false;
    *to = (Cell){(int)x,(int)y};
    return true;
}

// The first mark is reserved for the lead during a gathering.
static const Cell shop[] = {{5,3},{3,3},{3,-1},{6,3},{3,6},{6,-1},{6,1},{3,4},{4,-1}};
static const Cell gate[] = {{4,8},{0,7},{6,7},{-2,8},{8,6},{-2,9},{9,7},{1,7},{5,7},{7,7}};
enum { SHOP_SPOTS = sizeof shop/sizeof *shop, GATE_SPOTS = sizeof gate/sizeof *gate };

static int marks(const Game *g, int who, Cell start, Mark *out)
{
    const GamesVisit *v = &g->games_street[who];
    bool arena = v->venue.kind == COLISEUM;
    const Cell *spots = arena ? gate : shop;
    bool lead = !v->can && (v->round == GAMES_OVER ? v->place == 1 : who == SQUILLIAM);
    int n = 0;
    int total = arena ? GATE_SPOTS : SHOP_SPOTS;
    for (int i = 0; i < total; ++i) {
        if (!i && !lead && !v->can) continue;
        Cell p = spots[i], c;
        if (v->facing) p = (Cell){p.y,p.x};
        if (!offset((Cell){v->venue.x,v->venue.y},p,&c)) continue;
        if (distance(c,start) > GAMES_WALK) continue;
        if (!walk_guest_clear(g,who,c,c) || !room(g,who,c)) continue;
        int cost = i ? (lead ? 12 : 0)+4*((i-1)/2) : lead ? 0 : 6;
        out[n++] = (Mark){c,cost};
    }
    return n;
}

// One bounded search for all marks. A distant or disconnected diner
// can eat on their own street; a contestant never transfers to the gate.
static bool plan(Game *g, int who, Cell start)
{
    GamesVisit *v = &g->games_street[who];
    Mark stops[GATE_SPOTS > SHOP_SPOTS ? GATE_SPOTS : SHOP_SPOTS];
    int count = marks(g,who,start,stops);
    if (!count) return false;
    enum { SIDE = 2*GAMES_WALK+1 };
    typedef struct { Cell c; int parent, steps; } Node;
    static const Cell dirs[] = {{1,0},{0,1},{-1,0},{0,-1}};
    Node queue[SIDE*SIDE] = {{start,-1,0}};
    bool seen[SIDE][SIDE] = {0};
    seen[GAMES_WALK][GAMES_WALK] = true;
    int best = INT_MAX, goal = -1;
    for (int k = 0, end = 1; k < end; ++k) {
        Node from = queue[k];
        if (from.steps > best) break;
        for (int i = 0; i < count; ++i) {
            if (!same(from.c,stops[i].cell)) continue;
            int cost = from.steps+stops[i].cost;
            if (cost < best) {
                best = cost;
                goal = k;
            }
        }
        if (from.steps == GAMES_WALK || from.steps >= best) continue;
        for (int d = 0; d < 4; ++d) {
            Cell c;
            if (!offset(from.c,dirs[d],&c)) continue;
            int x = c.x-start.x+GAMES_WALK, y = c.y-start.y+GAMES_WALK;
            if (seen[y][x] || !walk_guest_clear(g,who,from.c,c)) continue;
            seen[y][x] = true;
            queue[end++] = (Node){c,k,from.steps+1};
        }
    }
    if (goal < 0) return false;
    v->mark = queue[goal].c;
    v->remaining = 0;
    for (int k = goal; k; k = queue[k].parent) v->route[v->remaining++] = queue[k].c;
    return true;
}

static bool invite(Game *g, int who, int index, int can, int place)
{
    if (index < 0 || !available(g,who) || !walk_guest_ready(g,who)) return false;
    GamesVisit *v = &g->games_street[who];
    if (v->phase && (!can || v->can)) return false;
    *v = (GamesVisit){.phase=GAMES_APPROACH,.venue=g->town.objects[index],.facing=g->town.flipped[index],
                      .can=can,.ticket=g->day.games.eaters[who].last,.round=g->day.games.round,.place=place};
    const Walker *w = &g->walkers[who];
    Cell start = w->elapsed ? w->route[w->remaining-1] : w->cell;
    if (plan(g,who,start)) return true;
    if (can && walk_guest_clear(g,who,start,start) && room(g,who,start)) {
        v->mark = start;
        return true;
    }
    *v = (GamesVisit){0};
    return false;
}

bool games_street_meal(Game *g, int who, int can)
{
    if ((unsigned)can >= CAN_COUNT || !games_eater(&g->day,who) || !g->day.games.eaters[who].full)
        return false;
    return invite(g,who,venue(g,true),can+1,0);
}

int games_street_gather(Game *g)
{
    int index = venue(g,false), round = g->day.games.round;
    if (index < 0 || !round) return 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (g->games_street[i].phase && !g->games_street[i].can) return 0;
    GamesPlace list[RESIDENT_COUNT];
    int n = games_ranking(&g->day,list), invited = 0;
    if (round == GAMES_OVER) {
        // Invite the winner first. Nobody else can take their place.
        if (!n || list[0].who != games_winner(&g->day) || !invite(g,list[0].who,index,0,1)) return 0;
        ++invited;
    }
    bool judge = invite(g,SQUILLIAM,index,0,0);
    for (int i = invited; i < n && invited < 4; ++i) {
        int who = list[i].who;
        if (round == GAMES_OVER && !g->day.games.eaters[who].rounds && !g->day.games.eaters[who].place) continue;
        if (invite(g,who,index,0,invited+1)) ++invited;
    }
    if (!invited && judge) g->games_street[SQUILLIAM] = (GamesVisit){0};
    return invited;
}

static bool current(const Game *g, int who)
{
    const GamesVisit *v = &g->games_street[who];
    if (!available(g,who)) return false;
    if (v->can) {
        const Eater *e = &g->day.games.eaters[who];
        if (!e->full || e->last != v->ticket) return false;
    } else if (v->round != g->day.games.round) return false;
    int index = venue(g,v->can != 0);
    if (index < 0) return false;
    Object o = g->town.objects[index];
    return o.kind == v->venue.kind && o.x == v->venue.x && o.y == v->venue.y &&
           g->town.flipped[index] == v->facing;
}

bool games_at_gate(const Game *g, int who)
{
    const GamesVisit *v = &g->games_street[who];
    return !v->can && (v->phase == GAMES_SETTLING || v->phase == GAMES_SALUTE) && current(g,who);
}

// A short shared pause lets diners take their first bite together. Nobody
// waits indefinitely for a missing contestant, or for a camera to catch up.
void games_street_tick(Game *g, bool held)
{
    bool coming[2] = {false,false}, contestant = false, champion = false, active = false;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        GamesVisit *v = &g->games_street[who];
        if (!v->phase) continue;
        if (!current(g,who) || (v->phase != GAMES_APPROACH &&
             (!same(v->mark,g->walkers[who].cell) || !walk_guest_clear(g,who,v->mark,v->mark) ||
              traffic(g,who,v->mark)))) {
            *v = (GamesVisit){0};
            continue;
        }
        active = true;
        if (v->phase == GAMES_APPROACH) coming[!!v->can] = true;
        if (!v->can && v->place) {
            contestant = true;
            if (v->place == 1) champion = true;
        }
    }
    if (!active) return;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        GamesVisit *v = &g->games_street[who];
        if (!v->phase) continue;
        if (!v->can && (!contestant || (v->round == GAMES_OVER && !champion))) {
            *v = (GamesVisit){0};
            continue;
        }
        if (held || v->phase == GAMES_APPROACH) continue;
        ++v->ticks;
        if (v->phase == GAMES_SETTLING) {
            if (v->ticks < (coming[!!v->can] ? (v->can ? 3 : 6)*SIM_HZ : GAMES_SETTLE)) continue;
            v->phase = v->can ? GAMES_BITE : GAMES_SALUTE;
            v->ticks = 0;
        } else if (v->phase == GAMES_BITE && v->ticks >= TASTE) {
            v->phase = GAMES_SALUTE;
            v->ticks = 0;
        } else if (v->phase == GAMES_SALUTE && v->ticks >= (v->can ? CELEBRATION_TICKS : GAMES_SENDOFF)) {
            *v = (GamesVisit){0};
        }
    }
}

bool games_street_step(Game *g, int who)
{
    GamesVisit *v = &g->games_street[who];
    Walker *w = &g->walkers[who];
    if (v->phase != GAMES_APPROACH) return true;
    if (w->elapsed) {
        walk_guest_hop(g,who,w->cell);
        return true;
    }
    Cell next = v->remaining ? v->route[v->remaining-1] : v->mark;
    if (distance(w->cell,next) != !!v->remaining || !walk_guest_clear(g,who,w->cell,next) ||
        (v->remaining ? traffic(g,who,next) : !room(g,who,next))) {
        if (++v->ticks < SIM_HZ/2) return true;
        v->ticks = 0;
        if (++v->retries <= 2 && plan(g,who,w->cell)) return true;
        if (!v->can || !walk_guest_clear(g,who,w->cell,w->cell) || !room(g,who,w->cell)) {
            *v = (GamesVisit){0};
            return false;
        }
        v->remaining = 0;
        v->mark = w->cell;
    }
    v->ticks = 0;
    if (v->remaining) {
        walk_guest_hop(g,who,v->route[--v->remaining]);
    } else {
        v->phase = GAMES_SETTLING;
        int center = v->venue.kind == COLISEUM ? -4 : 2;
        int64_t side = (int64_t)v->mark.x-v->venue.x-v->mark.y+v->venue.y;
        w->left = side > (v->facing ? -center : center);
        w->rest = 0;
    }
    return true;
}

bool games_biting(const Game *g, int who)
{
    return g->games_street[who].phase == GAMES_BITE && current(g,who);
}

float games_bite_frame(const Game *g, int who)
{
    // Keep the label visible through both bites; recover at native speed.
    float t = g->games_street[who].ticks+(float)g->clock.remainder;
    return t < 50 ? t*.4f : t-30;
}

bool games_judging(const Game *g)
{
    const GamesVisit *v = &g->games_street[SQUILLIAM];
    return v->phase == GAMES_SALUTE && v->ticks < GAMES_CALL && current(g,SQUILLIAM);
}

float games_cheer_frame(const Game *g, int who)
{
    const GamesVisit *v = &g->games_street[who];
    if (v->phase != GAMES_SALUTE || !current(g,who)) return -1;
    int f = v->ticks;
    if (!v->can) {
        // Squilliam calls the result. A ripple from the far side of the
        // gate answers him; the champion takes the last solo bow.
        int start = GAMES_CALL+5*v->place;
        if (v->round == GAMES_OVER && v->place == 1) {
            int solo = GAMES_SENDOFF-CELEBRATION_TICKS;
            start = f >= solo ? solo : GAMES_CALL-10;
        }
        f -= start;
    }
    return f >= 0 && f < CELEBRATION_TICKS ? f+(float)g->clock.remainder : -1;
}
