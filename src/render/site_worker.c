/* HEX-792: the worker is part of the construction sign's performance.
 * Read the scheduler's live addresses, including jobs resumed from old queues.
 * The worker uses no resident, street route or production timer of its own. */
#include "render/homes.h"

#include <math.h>

typedef struct {
    CityId id; // Original lot + 1 or a permanent City address.
    Object object;
    int facing;
    Footprint size;
    bool moving;
} ActiveSite;

typedef struct {
    Vector2 corner[TOWN_WORK_LIMIT], preferred[TOWN_WORK_LIMIT];
    int count;
    bool reserved;
    Vector2 actual;
} Seats;

typedef struct {
    Cell from, mark;
    bool left;
} Lane;

enum { SEAT_X = 92, SEAT_Y = 90 }; // Room for Patrick and a swinging hammer at 1x.

static HomeSprite address(const City *city, size_t i, size_t homes)
{
    return i < homes ? (HomeSprite){.home=city_home(city,i)} :
                       (HomeSprite){.branch=city_branch(city,i-homes)};
}

static int active_sites(const Game *g, ActiveSite sites[TOWN_WORK_LIMIT])
{
    if (g->mode != STORY) return 0;
    int count = 0;
    for (int lot = 0; lot < LOT_COUNT && count < TOWN_WORK_LIMIT; ++lot) {
        if (g->day.construction[lot] <= 0) continue;
        int i = day_lot_index(&g->day,lot);
        if (i < 0 || i >= g->town.count || g->town.objects[i].kind != lot_kinds[lot]) continue;
        sites[count++] = (ActiveSite){lot+1,g->town.objects[i],g->town.flipped[i],
                                     town_footprint(&g->town,footprints,i),i == g->moving};
    }
    size_t homes = city_home_count(g->city), total = homes+city_branch_count(g->city);
    for (size_t i = 0; i < total && count < TOWN_WORK_LIMIT; ++i) {
        const int *ticks = i < homes ? &city_home(g->city,i)->construction :
                                      &city_branch(g->city,i-homes)->construction;
        if (*ticks <= 0) continue;
        if (city_work_queued(g->city,&g->day,ticks)) break;
        HomeSprite s = address(g->city,i,homes);
        Object o = home_sprite_object(s);
        CityId id = home_sprite_id(s);
        int facing = home_sprite_facing(s);
        sites[count++] = (ActiveSite){id,o,facing,oriented(footprints[o.kind],facing),
                                     id == g->house_moving || id == g->branch_moving};
    }
    return count;
}

// Only a confirmed purchase gets an entrance. Preserve the other site's
// origin even when a lower-numbered lot is bought or a job ends early.
void site_started(Game *g, CityId id)
{
    ActiveSite sites[TOWN_WORK_LIMIT];
    int n = active_sites(g,sites);
    for (int i = 0; i < TOWN_WORK_LIMIT; ++i) {
        bool busy = false;
        for (int j = 0; j < n; ++j)
            if (sites[j].id == g->site_entry[i].id) busy = true;
        if (busy) continue;
        g->site_entry[i].id = id;
        g->site_entry[i].tick = g->clock.ticks;
        break;
    }
}

static Vector2 center(ActiveSite s)
{
    return project(s.object.x+(s.size.w-1)*.5f,s.object.y+(s.size.h-1)*.5f);
}

static bool close_to(Vector2 a, Vector2 b, float across, float high)
{
    return fabsf(a.x-b.x) < across && fabsf(a.y-b.y) < high;
}

// Keep the free step directly outside a neighboring entrance available.
// These checks have no effect on a resident's own routing choices.
static bool doorstep(const Game *g, Cell c, Vector2 p)
{
    const Cell neighbors[] = {{c.x+1,c.y},{c.x-1,c.y},{c.x,c.y+1},{c.x,c.y-1}};
    for (int i = 0; i < 4; ++i) {
        Cell q = neighbors[i];
        int index = town_at(&g->town,footprints,q);
        Vector2 d;
        if (index >= 0) {
            Object o = g->town.objects[index];
            Footprint f = footprints[o.kind];
            if (f.w == 1 && f.h == 1) continue;
            d = building_door(o,g->town.flipped[index]);
        } else {
            CityId id = city_at(g->city,q);
            if (!id) continue;
            HomeSprite s = {.home=city_address(g->city,id),.branch=city_location(g->city,id)};
            if (!s.home && !s.branch) continue;
            d = building_door(home_sprite_object(s),home_sprite_facing(s));
        }
        if (close_to(p,project(d.x,d.y),38,26)) return true;
    }
    return false;
}

// Work in unzoomed street coordinates, even for an off-camera address.
// The clock digits need 44px on each side at the smallest zoom and a
// swinging mallet reaches another 50. Allow for the wide grill's posts
// and the off-center sign on the school course.
static bool clear(const Game *g, Cell c, const ActiveSite *sites, int n, const Rectangle *lanes, int used)
{
    if (!town_land(g,c) || town_at(&g->town,footprints,c) >= 0 ||
        city_at(g->city,c) || city_obstacle(g->city,c) || day_find_at(&g->day,c) >= 0 ||
        day_clearing(&g->day,c,0) >= 0 || day_clearing(&g->day,c,1) >= 0) return false;
    Vector2 p = project(c.x,c.y);
    for (int i = 0; i < n; ++i) {
        int kind = sites[i].object.kind;
        float reach = kind == BOATING_SCHOOL ? 136 : fmaxf(96,catalog[kind].width*.5f);
        if (close_to(p,center(sites[i]),reach,130)) return false;
        Vector2 door = building_door(sites[i].object,sites[i].facing);
        if (close_to(p,project(door.x,door.y),76,95)) return false;
    }
    for (int i = 0; i < used; ++i)
        if (CheckCollisionPointRec(p,lanes[i])) return false;
    return !doorstep(g,c,p);
}

// A one-cell walk can cut the corner of a reserved rectangle even when
// both endpoints are clear. Check the entire projected step.
static bool near_step(Vector2 a, Vector2 b, Vector2 p, float across, float high)
{
    return fminf(fabsf(a.x-p.x),fabsf(b.x-p.x)) < across &&
           fminf(fabsf(a.y-p.y),fabsf(b.y-p.y)) < high;
}

// Check Stan's usual walk at quarter-tile intervals (8 by 4 projected
// pixels). Pad each sample by half that distance. Keep the 36 by 46
// body clear on the step and allow 48 by 73 at the hammering mark.
static int entrance_cost(Vector2 start, Vector2 post, Vector2 mark, Vector2 from)
{
    int steps = (int)roundf(fabsf(post.x-start.x)/8);
    int cost = 0;
    for (int i = 0; i < steps; ++i) {
        float t = (float)i/steps;
        Vector2 p = {start.x+(post.x-start.x)*t,start.y+(post.y-start.y)*t};
        if (near_step(mark,from,p,36+4,46+2)) return 1600;
        if (close_to(mark,p,48+4,73+2)) cost = 900;
    }
    return cost;
}

// A reserved seat and Stan's post are hard limits. Use fixed endpoints
// so his progress can't move anyone.
static int lane_cost(const Game *g, const Seats *seats, Vector2 a, Vector2 b)
{
    if (seats->reserved && near_step(a,b,seats->actual,SEAT_X,SEAT_Y)) return -1;
    int cost = 0;
    const Winter *w = &g->winter;
    if (w->visitor && w->guided) {
        Vector2 post = project(w->post.x,w->post.y);
        if (near_step(a,b,post,74,80)) return -1;
        Vector2 start = project(w->entrance.x,w->entrance.y);
        cost = entrance_cost(start,post,a,b);
    }
    // Leave the most likely seat free first. Allow two or three tile
    // steps for alternatives around the corner and the nearest open seat.
    for (int i = 0; i < seats->count; ++i) {
        if (near_step(a,b,seats->preferred[i],SEAT_X,SEAT_Y)) return cost+2000;
        if (near_step(a,b,seats->corner[i],SEAT_X+64,SEAT_Y+32)) cost += 160;
        else if (near_step(a,b,seats->corner[i],SEAT_X+96,SEAT_Y+48)) cost += 60;
        if (near_step(a,b,seats->preferred[i],SEAT_X+96,SEAT_Y+48)) cost += 120;
    }
    return cost;
}

// Prefer a mark visible past the foreground even if it leaves less
// room for a fallback seat. A lamp might hide an arm; a house can
// hide the whole worker. Only use layout data, never loaded art.
static int cover_cost(const Game *g, Vector2 p)
{
    int cost = 0;
    for (int i = 0; i < g->town.count; ++i) {
        Object o = g->town.objects[i];
        Footprint f = town_footprint(&g->town,footprints,i);
        Vector2 q = project(o.x+(f.w-1)*.5f,o.y+(f.h-1)*.5f);
        float half = catalog[o.kind].width*.5f;
        if (q.y < p.y || !close_to(p,q,half+20,o.kind == GARDEN ? 30 : 170)) continue;
        // Small cottages narrow toward the roof. Larger buildings can
        // cover a worker almost to the edge of their footprint.
        float across = f.w == 2 && f.h == 2 ? half*.5f : half-20;
        if (f.w >= 2 && f.h >= 2 && close_to(p,q,across,110)) return 600;
        cost = 120;
    }
    size_t homes = city_home_count(g->city), total = homes+city_branch_count(g->city);
    for (size_t i = 0; i < total; ++i) {
        HomeSprite s = address(g->city,i,homes);
        Object o = home_sprite_object(s);
        Footprint f = oriented(footprints[o.kind],home_sprite_facing(s));
        Vector2 q = project(o.x+(f.w-1)*.5f,o.y+(f.h-1)*.5f);
        if (q.y < p.y) continue;
        float half = catalog[o.kind].width*.5f;
        if (close_to(p,q,half-20,110)) return 600;
        if (close_to(p,q,half+20,185)) cost = 120;
    }
    return cost;
}

// Approach along a single free tile edge, facing in toward the site.
// Prefer the shoulder opposite Patrick's usual seat. In a tight space
// shorten the entrance to a standing start; never walk through a neighbor.
static bool stage(const Game *g, const ActiveSite *sites, int n, int index,
                  const Seats *seats, const Rectangle *lanes, int used, Lane *lane)
{
    ActiveSite s = sites[index];
    Vector2 base = center(s);
    float best = INFINITY;
    Cell mark = {0}, from = {0};
    bool left = false;
    int side = s.facing == 1 || s.facing == 2 ? 1 : -1;
    for (int y = -3; y < s.size.h+4; ++y) {
        for (int x = -3; x < s.size.w+4; ++x) {
            Cell c = {s.object.x+x,s.object.y+y};
            Vector2 p = project(c.x,c.y);
            float dx = p.x-base.x, dy = p.y-base.y;
            if (dy < -64 || dy > 80 || fabsf(dx) > 192) continue;
            float cost = fabsf(dx)-96 + fabsf(dy-20) + (side*dx < 0 ? 20 : 0);
            // A corner parcel can leave only the uphill side on owned sand.
            if (dy < 0) cost += 96;
            int risk = lane_cost(g,seats,p,p);
            if (risk < 0) continue;
            cost += risk;
            if (cost >= best || !clear(g,c,sites,n,lanes,used)) continue;
            bool paved = town_inside(c) ? g->town.paths[c.y][c.x] : city_paved(g->city,c);
            if (paved) cost += 12;
            int cover = cover_cost(g,p);
            if (cover) cost += seats->count ? cover : 120;
            // Don't back into pedestrians on the uphill road or disappear
            // behind distant decorations just to clear a fallback seat.
            if (seats->count && ((paved && dy < 0) || (cover && fabsf(dx) > 128))) cost += 208;
            if (cost >= best) continue;
            Cell steps[] = {{c.x-(dx < 0),c.y-(dx > 0)},{c.x+(dx > 0),c.y+(dx < 0)}};
            Cell start = c;
            for (int k = 0; k < 2; ++k) {
                Cell q = steps[k];
                if (lane_cost(g,seats,p,project(q.x,q.y)) != risk || !clear(g,q,sites,n,lanes,used)) continue;
                start = q;
                break;
            }
            // A clear walk matters more than a distant fallback seat.
            // Keep the usual standing penalty before Patrick moves in.
            if (start.x == c.x && start.y == c.y) cost += seats->count ? 480 : 24;
            if (cost >= best) continue;
            best = cost;
            mark = c;
            from = start;
            left = dx > 0;
        }
    }
    if (!isfinite(best)) return false;
    *lane = (Lane){from,mark,left};
    return true;
}

static Rectangle space(Lane lane, float across, float high)
{
    Vector2 a = project(lane.from.x,lane.from.y), b = project(lane.mark.x,lane.mark.y);
    return (Rectangle){fminf(a.x,b.x)-across,fminf(a.y,b.y)-high,
                       fabsf(a.x-b.x)+2*across,fabsf(a.y-b.y)+2*high};
}

static SitePose pose(const Game *g, CityId id, Lane lane)
{
    Cell mark = lane.mark, from = lane.from;
    unsigned long long age = WORKER_WALK;
    for (int i = 0; i < TOWN_WORK_LIMIT; ++i)
        if (g->site_entry[i].id == id) age = g->clock.ticks-g->site_entry[i].tick;
    bool walk = age < WORKER_WALK && (mark.x != from.x || mark.y != from.y);
    float t = walk ? (float)age/WORKER_WALK : 1;
    Vector2 position = {from.x+t*(mark.x-from.x),from.y+t*(mark.y-from.y)};
    float frame = walk ? age : (g->clock.ticks+37*(id%WORKER_HAMMER))%WORKER_HAMMER;
    return (SitePose){position,frame,lane.left,walk};
}

// Compute both lanes before anyone moves. Only rendering uses Patrick's
// actual seat (the last resort if all alternative seats were obstructed).
static int plan(const Game *g, Rectangle *clearance, SitePose *out)
{
    ActiveSite sites[TOWN_WORK_LIMIT];
    Rectangle lanes[TOWN_WORK_LIMIT];
    int n = active_sites(g,sites), used = 0, count = 0;
    Seats seats = {0};
    for (int i = 0; i < n; ++i) {
        ActiveSite s = sites[i];
        if (!day_present(&g->day,PATRICK) || civilian_house_kind(s.object.kind)) continue;
        Cell c;
        if (!builder_preferred_seat(g,s.object,s.size,s.facing,&c)) continue;
        bool rear = s.facing & 2;
        seats.corner[seats.count] = project(s.object.x+(rear ? -1 : s.size.w),s.object.y+(rear ? -1 : s.size.h));
        seats.preferred[seats.count++] = project(c.x,c.y);
    }
    const Walker *p = &g->walkers[PATRICK];
    if (out && g->day.builder && p->build_site == g->day.builder) {
        seats.reserved = true;
        seats.actual = project(p->build_mark.x,p->build_mark.y);
    }
    for (int i = 0; i < n; ++i) {
        Lane lane;
        if (!stage(g,sites,n,i,&seats,lanes,used,&lane)) continue;
        lanes[used++] = space(lane,108,100);
        if (clearance) clearance[count++] = space(lane,SEAT_X,SEAT_Y);
        else if (!sites[i].moving) out[count++] = pose(g,sites[i].id,lane);
    }
    return count;
}

int site_clearance(const Game *g, Rectangle lanes[TOWN_WORK_LIMIT])
{
    return plan(g,lanes,NULL);
}

int site_poses(const Game *g, SitePose out[TOWN_WORK_LIMIT])
{
    return plan(g,NULL,out);
}
