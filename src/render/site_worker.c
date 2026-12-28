/* HEX-792: the worker is part of the construction sign's performance.
 * Read the scheduler's live addresses, including jobs resumed from old queues.
 * No resident, route reservation, production step or elapsed-time update. */
#include "render/homes.h"

#include <math.h>

typedef struct {
    CityId id; // Original lot + 1 or a permanent City address.
    Object object;
    int facing;
    Footprint size;
    bool moving;
} ActiveSite;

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
    // Leave room for Stan and the swinging hammer. Use his fixed post so
    // the worker doesn't change sides as Stan walks up to the shooter.
    const Winter *w = &g->winter;
    if (w->visitor && w->guided && close_to(p,project(w->post.x,w->post.y),74,80)) return false;
    for (int i = 0; i < used; ++i)
        if (CheckCollisionPointRec(p,lanes[i])) return false;
    return !doorstep(g,c,p);
}

// Patrick aims for the outer corner and its neighbors (stage_builder).
// Allow two extra grid steps around his seat at either site, even before
// dispatch. Don't follow the pedestrians that can affect his final choice.
static int seat_cost(const ActiveSite *sites, int n, Vector2 p)
{
    int cost = 0;
    for (int i = 0; i < n; ++i) {
        ActiveSite s = sites[i];
        if (civilian_house_kind(s.object.kind)) continue;
        bool rear = s.facing & 2;
        Vector2 corner = project(s.object.x+(rear ? -1 : s.size.w),s.object.y+(rear ? -1 : s.size.h));
        if (close_to(p,corner,92+32,90+16)) return 240;
        if (close_to(p,corner,92+64,90+32)) cost = 40;
    }
    return cost;
}

static bool obscured(const Game *g, Vector2 p)
{
    if (walk_obscured(&g->town,p)) return true;
    size_t homes = city_home_count(g->city), total = homes+city_branch_count(g->city);
    for (size_t i = 0; i < total; ++i) {
        HomeSprite s = address(g->city,i,homes);
        Object o = home_sprite_object(s);
        Footprint f = oriented(footprints[o.kind],home_sprite_facing(s));
        Vector2 q = project(o.x+(f.w-1)*.5f,o.y+(f.h-1)*.5f);
        if (q.y >= p.y && close_to(p,q,catalog[o.kind].width*.5f+20,185)) return true;
    }
    return false;
}

// Approach along a single free tile edge, facing in toward the site.
// Prefer the shoulder opposite Patrick's usual seat. In a tight space
// shorten the entrance to a standing start; never walk through a neighbor.
static bool stage(const Game *g, const ActiveSite *sites, int n, int index,
                  Rectangle *lanes, int used, SitePose *pose)
{
    ActiveSite s = sites[index];
    Vector2 base = center(s);
    float best = INFINITY;
    Cell mark = {0}, from = {0};
    bool left = false;
    bool help = day_present(&g->day,PATRICK);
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
            int risk = help ? seat_cost(sites,n,p) : 0;
            cost += risk;
            if (cost >= best || !clear(g,c,sites,n,lanes,used)) continue;
            bool paved = town_inside(c) ? g->town.paths[c.y][c.x] : city_paved(g->city,c);
            if (paved) cost += 12;
            if (obscured(g,p)) cost += 120;
            Cell back = {c.x-(dx < 0),c.y-(dx > 0)};
            Cell front = {c.x+(dx > 0),c.y+(dx < 0)};
            Cell start = c;
            if (clear(g,back,sites,n,lanes,used) && (!help || seat_cost(sites,n,project(back.x,back.y)) <= risk)) start = back;
            else if (clear(g,front,sites,n,lanes,used) && (!help || seat_cost(sites,n,project(front.x,front.y)) <= risk)) start = front;
            else cost += 24;
            if (cost >= best) continue;
            best = cost;
            mark = c;
            from = start;
            left = dx > 0;
        }
    }
    if (!isfinite(best)) return false;
    // Reserve the full approach so the next mark stays fixed during the walk.
    Vector2 a = project(from.x,from.y), b = project(mark.x,mark.y);
    lanes[used] = (Rectangle){fminf(a.x,b.x)-108,fminf(a.y,b.y)-100,
                              fabsf(a.x-b.x)+216,fabsf(a.y-b.y)+200};
    unsigned long long age = WORKER_WALK;
    for (int i = 0; i < TOWN_WORK_LIMIT; ++i)
        if (g->site_entry[i].id == s.id) age = g->clock.ticks-g->site_entry[i].tick;
    bool walk = age < WORKER_WALK && (mark.x != from.x || mark.y != from.y);
    float t = walk ? (float)age/WORKER_WALK : 1;
    Vector2 position = {from.x+t*(mark.x-from.x),from.y+t*(mark.y-from.y)};
    float frame = walk ? age : (g->clock.ticks+37*(s.id%WORKER_HAMMER))%WORKER_HAMMER;
    *pose = (SitePose){position,frame,left,walk};
    return true;
}

int site_poses(const Game *g, SitePose out[TOWN_WORK_LIMIT])
{
    ActiveSite sites[TOWN_WORK_LIMIT];
    Rectangle lanes[TOWN_WORK_LIMIT];
    int n = active_sites(g,sites), used = 0, count = 0;
    for (int i = 0; i < n; ++i) {
        if (sites[i].moving || !stage(g,sites,n,i,lanes,used,&out[count])) continue;
        ++used;
        // A blocked corner can force Patrick farther out. Yield the space
        // without swapping sides or releasing this lane to the other worker.
        const Walker *pat = &g->walkers[PATRICK];
        Vector2 p = out[count].position;
        if (g->day.builder && pat->build_site &&
            close_to(project(p.x,p.y),project(pat->build_mark.x,pat->build_mark.y),92,90)) continue;
        ++count;
    }
    return count;
}
