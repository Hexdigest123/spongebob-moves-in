#include "render/homes.h"
#include "render/civilian.h"
#include "render/lighting.h"

#include <math.h>
#include <stdlib.h>

static float door_progress(const CityHome *h)
{
    float t = (float)h->elapsed/HOUSE_DOOR;
    return h->phase == HOUSE_ENTER ? t : 1-t;
}

Vector2 civilian_position(const CityHome *h)
{
    Vector2 from = {h->cell.x,h->cell.y}, to = {h->next.x,h->next.y};
    float t = (float)h->elapsed/HOUSE_STEP;
    if (h->phase == HOUSE_SITE) return (Vector2){h->at.x+.5f,h->at.y+.5f};
    if (h->phase == HOUSE_INSIDE) return building_door(home_object(h),h->facing);
    if (h->phase == HOUSE_ENTER || h->phase == HOUSE_EXIT) {
        to = building_door(home_object(h),h->facing);
        t = door_progress(h);
    }
    return (Vector2){from.x+t*(to.x-from.x),from.y+t*(to.y-from.y)};
}

static int compare_sprites(const void *a, const void *b)
{
    const HomeSprite *x = a, *y = b;
    if (x->foreground != y->foreground) return x->foreground ? 1 : -1;
    // A located house can share the foreground with several meal recipients.
    if (x->foreground && x->fish != y->fish) return x->fish ? 1 : -1;
    if (x->depth != y->depth) return x->depth < y->depth ? -1 : 1;
    if (x->fish != y->fish) return x->fish ? -1 : 1;
    if (x->rear_pennant != y->rear_pennant) return x->rear_pennant ? -1 : 1;
    if (!!x->pennant != !!y->pennant) return x->pennant ? 1 : -1;
    CityId a_id = home_sprite_id(*x), b_id = home_sprite_id(*y);
    return (a_id > b_id) - (a_id < b_id);
}

static bool append(HomeView *view, size_t *capacity, HomeSprite sprite)
{
    if (view->count == *capacity) {
        if (*capacity > SIZE_MAX/2/sizeof(HomeSprite)) return false;
        size_t n = *capacity ? *capacity*2 : 16;
        HomeSprite *items = realloc(view->items,n*sizeof *items);
        if (!items) return false;
        view->items = items;
        *capacity = n;
    }
    view->items[view->count++] = sprite;
    return true;
}

// A 3x5 shop has two corners at the same depth as its center. Only the
// pennant against the rear edge belongs behind the sign. Compute one sort
// key per length so ties stay transitive even with several adjacent shops.
static bool rear_pennant(const City *city, Cell at, double depth)
{
    Cell ahead[] = {{at.x+1,at.y},{at.x,at.y+1}};
    for (int i = 0; i < 2; ++i) {
        CityId id = city_at(city,ahead[i]);
        CityRecord r;
        if (!id || !city_get(city,id,&r) || r.type != CITY_BUILDING) continue;
        Object o = r.building.object;
        Footprint fp = oriented(footprints[o.kind],r.building.facing);
        if (depth == 2*((double)o.x+o.y)+fp.w+fp.h-2) return true;
    }
    return false;
}

static bool append_object(const Game *g, const Art *art, Rectangle area, HomeView *view,
                          size_t *capacity, HomeSprite s)
{
    Object o = home_sprite_object(s);
    if ((unsigned)o.kind >= KIND_COUNT) return true;
    int facing = home_sprite_facing(s);
    s.box = object_box(g,art,o,facing);
    if (!CheckCollisionRecs(s.box,area)) return true;
    Footprint fp = oriented(footprints[o.kind],facing);
    s.depth = 2*((double)o.x+o.y)+fp.w+fp.h-2;
    if (s.pennant) s.rear_pennant = rear_pennant(g->city,s.pennant->at,s.depth);
    s.opacity = 1;
    s.foreground = located_address(g,home_sprite_id(s));
    return append(view,capacity,s);
}

static float rent_radius(const Game *g)
{
    return fminf(28,27*zoom_scale(g->camera.zoom));
}

static Vector2 rent_center(HomeSprite s, float r)
{
    return (Vector2){s.box.x+s.box.width*.5f+s.rent_offset.x,s.box.y-r-8+s.rent_offset.y};
}

HouseFrame house_frame(int kind)
{
    static const HouseFrame frames[] = {
        [CIVILIAN_HOME-CIVILIAN_HOME] = {245,401,172,365},
        [CIVILIAN_TOWER-CIVILIAN_HOME] = {202,462,119,404},
        [CIVILIAN_BEND-CIVILIAN_HOME] = {231,496,122,474},
        [CIVILIAN_TERRACE-CIVILIAN_HOME] = {309,530,237,491},
        [CIVILIAN_PIER-CIVILIAN_HOME] = {300,458,204,394}
    };
    _Static_assert(sizeof frames/sizeof *frames == CIVILIAN_STYLES, "One frame per civilian house");
    return frames[kind-CIVILIAN_HOME];
}

Rectangle roof_rent_box(const Game *g, const CityHome *home)
{
    int kind = city_house_kind(home->id);
    HouseFrame frame = house_frame(kind);
    float width = catalog[kind].width*zoom_scale(g->camera.zoom);
    float height = width*frame.height/frame.width;
    Vector2 foot = cell_screen(g->camera,home->at.x+.5,home->at.y+.5);
    HomeSprite s = {.box={foot.x-width/2,foot.y-catalog[kind].anchor*height,width,height}};
    float r = rent_radius(g);
    Vector2 p = rent_center(s,r);
    r += 6; // Include the hover rim, bob and full hit circle.
    return (Rectangle){p.x-r,p.y-r,2*r,2*r};
}

// Use the same footprint and sprite dimensions as object_box, but omit the
// camera translation. A fractional pan must not break a near-tangent tie.
typedef struct { double x, y; } RentPoint;
typedef struct { double x, y; float width, height; } RentPlate;

static RentPoint roof_top(Object o, int facing, Rectangle box, Vector2 step)
{
    Footprint fp = oriented(footprints[o.kind],facing);
    double x = o.x+(fp.w-1)*.5, y = o.y+(fp.h-1)*.5;
    return (RentPoint){(x-y)*step.x,(x+y)*step.y-catalog[o.kind].anchor*box.height};
}

static bool clear_rent(RentPoint p, float r, const RentPlate *plates, int count)
{
    for (int i = 0; i < count; ++i) {
        RentPlate b = plates[i];
        if (p.x+r < b.x || p.x-r > b.x+b.width) continue;
        Rectangle box = {b.x-p.x,b.y-p.y,b.width,b.height};
        if (CheckCollisionCircleRec((Vector2){0},r,box)) return false;
    }
    return true;
}

// Include originals whose other addresses are offscreen.
enum { MAX_NUMBERS = BRANCH_LIMIT*STATION_COUNT, MAX_PLATES = MAX_NUMBERS+POST_CONTROLS, RENT_PASSES = 3 };
typedef struct {
    RentPlate plates[MAX_PLATES];
    int numbers, count;
} RentObstacles;

static void rent_obstacles(const Game *g, const Art *art, Rectangle area, Vector2 step, RentObstacles *obstacles)
{
    RentPlate *plates = obstacles->plates;
    bool numbered[KIND_COUNT] = {0};
    int count = 0;
    size_t branches = city_branch_count(g->city);
    for (size_t i = 0; i < branches+g->town.count && count < MAX_NUMBERS; ++i) {
        const CityBranch *b = i < branches ? city_branch(g->city,i) : NULL;
        Object o = b ? branch_object(b) : g->town.objects[i-branches];
        if ((unsigned)o.kind >= KIND_COUNT) continue;
        if (b) numbered[o.kind] = true;
        else if (!numbered[o.kind]) continue;
        int facing = b ? b->facing : g->town.flipped[i-branches];
        Rectangle box = object_box(g,art,o,facing);
        if (!CheckCollisionRecs(box,area)) continue;
        RentPoint top = roof_top(o,facing,box,step);
        box.x = -box.width*.5f;
        box.y = 0;
        Rectangle p = shop_number_box(g,o.kind,box,facing,b,NULL);
        if (p.width) plates[count++] = (RentPlate){top.x+p.x,top.y+p.y,p.width,p.height};
    }
    // The HUD has already made space for the natural roof positions. Keep
    // its actual controls clear throughout both searches for a new position.
    obstacles->numbers = count;
    Rectangle bounds[POST_CONTROLS];
    int controls = g->post_controls ? g->post_controls(g,art,bounds) : 0;
    double z = zoom_scale(g->camera.zoom);
    double dx = g->camera.center.x*z-VIEW_W*.5, dy = g->camera.center.y*z-VIEW_H*.5;
    for (int i = 0; i < controls; ++i) {
        Rectangle b = bounds[i];
        plates[count++] = (RentPlate){dx+b.x,dy+b.y,b.width,b.height};
    }
    obstacles->count = count;
}

typedef struct {
    HomeSprite *sprite;
    RentPoint roof, center;
    bool constrained, move;
} RentCoin;

static int coin_column(const void *a, const void *b)
{
    const RentCoin *x = a, *y = b;
    return (x->center.x > y->center.x) - (x->center.x < y->center.x);
}

static double distance_sq(RentPoint a, RentPoint b)
{
    double dx = a.x-b.x, dy = a.y-b.y;
    return dx*dx+dy*dy;
}

// Prefer clearance for both bobs and one hover. Reject a candidate that
// creates or worsens a rim overlap with any neighbor in this snapshot, or
// has less room than the best so far. Adjacent candidates usually fail
// against the same neighbor, so try that one first.
static double clearance(const RentCoin *coin, RentPoint p, float touch, RentPoint *near, size_t count, double space)
{
    double best = (touch+6)*(touch+6);
    for (size_t i = 0; i < count; ++i) {
        RentPoint q = near[i];
        double d = distance_sq(q,p);
        if (d < space || (d < touch*touch && d < distance_sq(q,coin->center))) {
            near[i] = near[0];
            near[0] = q;
            return -1;
        }
        if (d < best) best = d;
    }
    return best;
}

// Retain the original six-pixel search for numbers. For colliding coins
// try finer steps and stay near the roof, even in a tightly packed block.
static void shift_rent(const RentCoin *coin, float r, const RentObstacles *obstacles, RentPoint *near, size_t total)
{
    HomeSprite *s = coin->sprite;
    RentPoint p = coin->roof;
    RentPlate nearby[MAX_PLATES];
    int n = 0;
    float down = near ? fminf(RENT_RISE,s->box.height) : s->box.height;
    // Near the posts let the rim touch the side of the house. Otherwise a
    // row of controls can force a coin all the way down into the street.
    float half = s->box.width*.5f, side = half, reach = half+2*r+6;
    for (int j = 0; j < obstacles->count; ++j) {
        RentPlate b = obstacles->plates[j];
        if (b.x <= p.x+reach && b.x+b.width >= p.x-reach &&
            b.y <= p.y+down+r+6 && b.y+b.height >= p.y-RENT_RISE-r-6) {
            nearby[n++] = b;
            if (j >= obstacles->numbers) side = half+r;
        }
    }
    float step = near ? 3 : 6;
    float limit = INFINITY, best = INFINITY;
    double space = 0;
    for (float dy = 0; dy <= down && dy*dy < limit; dy += step) {
        for (float dx = 0; dx <= side && dx*dx+dy*dy < limit; dx += step) {
            Vector2 offsets[] = {{dx,dy},{-dx,dy},{dx,-dy},{-dx,-dy}};
            for (int k = 0; k < 4; ++k) {
                Vector2 d = offsets[k];
                RentPoint q = {p.x+d.x,p.y+d.y};
                if (d.y < -RENT_RISE) continue;
                double gap = clearance(coin,q,2*r+4,near,total,space);
                if (gap < space || (gap == space && dx*dx+dy*dy >= best) || !clear_rent(q,r+6,nearby,n)) continue;
                space = gap;
                best = dx*dx+dy*dy;
                s->rent_offset = d;
                if (gap >= (2*r+10)*(2*r+10)) {
                    limit = best;
                    break;
                }
            }
        }
    }
}

// Freeze centers for one pass, so a change can travel only one neighbor
// at a time. Sorting by x limits each search to the columns it can reach.
static bool separate_rents(RentCoin *coins, RentPoint *near, size_t n, float r, const RentObstacles *obstacles,
                           bool reverse)
{
    for (size_t i = 0; i < n; ++i) {
        Vector2 d = coins[i].sprite->rent_offset;
        coins[i].center = (RentPoint){coins[i].roof.x+d.x,coins[i].roof.y+d.y};
        coins[i].move = false;
    }
    qsort(coins,n,sizeof *coins,coin_column);
    // Keep the plate-constrained coin first; older address wins ties.
    // Swap priority on the next pass if the first choice couldn't move.
    float touch = 2*r+4, gap = touch+6;
    bool conflict = false;
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = i+1; j < n && coins[j].center.x < coins[i].center.x+touch; ++j) {
            if (distance_sq(coins[i].center,coins[j].center) >= touch*touch) continue;
            bool keep = coins[i].constrained != coins[j].constrained ? coins[i].constrained :
                        coins[i].sprite->home->id < coins[j].sprite->home->id;
            if (reverse) keep = !keep;
            coins[keep ? j : i].move = true;
            conflict = true;
        }
    }
    for (size_t i = 0; i < n; ++i) {
        if (!coins[i].move) continue;
        float reach = coins[i].sprite->box.width*.5f+r+gap;
        size_t a = i, b = i+1;
        while (a && coins[a-1].center.x >= coins[i].roof.x-reach) --a;
        while (b < n && coins[b].center.x <= coins[i].roof.x+reach) ++b;
        // Drop the rest of this column: no candidate leaves the roof's band.
        size_t m = 0;
        for (size_t j = a; j < b; ++j)
            if (j != i && fabs(coins[j].center.y-coins[i].roof.y) <= RENT_RISE+gap) near[m++] = coins[j].center;
        shift_rent(&coins[i],r,obstacles,near,m);
    }
    return conflict;
}

static void place_rents(const Game *g, const Art *art, HomeView view, Rectangle area)
{
    RentObstacles obstacles;
    float r = rent_radius(g);
    Vector2 step = project(zoom_scale(g->camera.zoom),0);
    RentCoin *coins = NULL;
    RentPoint *near = NULL;
    size_t n = 0;
    for (size_t i = 0; i < view.count; ++i) {
        HomeSprite *s = &view.items[i];
        if (s->fish || s->home->rent || s->home->construction) continue;
        if (!n) {
            rent_obstacles(g,art,area,step,&obstacles);
            coins = malloc(view.count*sizeof *coins);
            near = malloc(view.count*sizeof *near);
        }
        RentCoin c = {.sprite=s,.roof=roof_top(home_object(s->home),s->home->facing,s->box,step)};
        c.roof.y -= r+8;
        c.constrained = !clear_rent(c.roof,r+6,obstacles.plates,obstacles.count);
        if (c.constrained) shift_rent(&c,r,&obstacles,NULL,0);
        if (coins) coins[n] = c;
        ++n;
    }
    for (int pass = 0; coins && near && n > 1 && pass < RENT_PASSES; ++pass)
        if (!separate_rents(coins,near,n,r,&obstacles,pass & 1)) break;
    free(near);
    free(coins);
}

static Rectangle expanded(Rectangle area, float x, float y)
{
    return (Rectangle){area.x-x,area.y-y,area.width+2*x,area.height+2*y};
}

HomeView visible_homes(const Game *g, const Art *art, Rectangle area)
{
    HomeView view = {0};
    if (g->mode != STORY || !g->city) return view;
    size_t count = city_home_count(g->city), capacity = 0;
    float z = zoom_scale(g->camera.zoom);
    float max_width = 0, max_height = 0;
    for (int k = CIVILIAN_HOME; count && k <= CIVILIAN_LAST; ++k) {
        Rectangle box = object_box(g,art,(Object){.kind=k},0);
        max_width = fmaxf(max_width,box.width);
        max_height = fmaxf(max_height,box.height);
    }
    // Each pass needs one neighbor beyond the previous bounds, even for
    // a pointer query that barely touches a house. Each coin can reach one
    // radius past the side and [-RENT_RISE,height] from the roof marker.
    // The marker's r+8 lift plus r+6 plate clearance also covers both rims.
    bool rents = g->tool == BROWSE && city_branch_count(g->city);
    float r = rent_radius(g), gap = 2*r+14, pad = max_width+2*r+gap, rise = max_height+RENT_RISE+gap;
    Rectangle roofs = expanded(area,RENT_PASSES*pad,RENT_PASSES*rise);
    for (size_t i = 0; i < count; ++i) {
        const CityHome *h = city_home(g->city,i);
        Vector2 foot = cell_screen(g->camera,h->at.x+.5,h->at.y+.5);
        Rectangle bounds = rents && !h->rent && !h->construction ? roofs : area;
        if (foot.x+max_width*.5f >= bounds.x && foot.x-max_width*.5f <= bounds.x+bounds.width &&
            foot.y+max_height >= bounds.y && foot.y-max_height <= bounds.y+bounds.height &&
            (g->tool != PLACE || g->house_moving != h->id) &&
            !append_object(g,art,bounds,&view,&capacity,(HomeSprite){.home=h})) break;
        if (h->construction || h->phase == HOUSE_SITE || h->phase == HOUSE_INSIDE) continue;
        float opacity = 1;
        if (h->phase == HOUSE_ENTER || h->phase == HOUSE_EXIT) opacity -= door_progress(h);
        if (opacity <= 0) continue;
        Vector2 pos = civilian_position(h);
        Vector2 feet = cell_screen(g->camera,pos.x,pos.y);
        float scale = z*(.52f+.48f*opacity);
        Vector2 anchor = civilian_foot(h->look,h->left);
        float width = civilian_width(h->look)*scale;
        Rectangle box = {feet.x-width*anchor.x,feet.y-78*anchor.y*scale,width,78*scale};
        bool match = civilian_match(g,i,h);
        bool front = g->house_follow == h->id || h->wish.eating > 0 || match;
        if (front) opacity = fmaxf(.5f,opacity);
        HomeSprite fish = {.home=h,.box=box,.depth=2*((double)pos.x+pos.y),
                           .opacity=opacity,.fish=true,.foreground=front};
        if (CheckCollisionRecs(box,area) && !append(&view,&capacity,fish)) break;
    }
    count = city_branch_count(g->city);
    if (rents && view.count) {
        // A street or pointer query may contain only the extra neighbors.
        // Skip the HUD and rent searches if none of those coins can be used.
        for (size_t i = 0; i < view.count; ++i) {
            HomeSprite s = view.items[i];
            if (!s.fish && !s.home->rent && !s.home->construction && CheckCollisionRecs(s.box,area)) {
                place_rents(g,art,view,expanded(roofs,pad,rise));
                break;
            }
        }
        // Extra neighbors affect placement only, never drawing or picking.
        size_t n = 0;
        for (size_t i = 0; i < view.count; ++i)
            if (CheckCollisionRecs(view.items[i].box,area)) view.items[n++] = view.items[i];
        view.count = n;
    }
    for (size_t i = 0; i < count; ++i) {
        const CityBranch *b = city_branch(g->city,i);
        if (g->tool == PLACE && g->branch_moving == b->id) continue;
        if (!append_object(g,art,area,&view,&capacity,(HomeSprite){.branch=b})) break;
    }
    count = city_pennant_count(g->city);
    for (size_t i = 0; i < count; ++i) {
        const CityPennant *p = city_pennant(g->city,i);
        if (!p->placed || (g->tool == PLACE && g->pennant_moving == p->id)) continue;
        if (!append_object(g,art,area,&view,&capacity,(HomeSprite){.pennant=p})) break;
    }
    count = city_ride_count(g->city);
    for (size_t i = 0; i < count; ++i) {
        const Ride *ride = city_ride(g->city,i);
        Footprint fp = ride_lot(ride->kind,ride->facing);
        HomeSprite s = {.ride=ride,.box=ride_box(g,ride),.opacity=1};
        s.depth = 2*((double)ride->at.x+ride->at.y)+fp.w+fp.h-2;
        if (CheckCollisionRecs(s.box,area) && !append(&view,&capacity,s)) break;
    }
    if (view.count > 1) qsort(view.items,view.count,sizeof *view.items,compare_sprites);
    return view;
}

HomeView scene_homes(const Game *g, const Art *art)
{
    // Include offscreen roofs whose cast shadows or pools reach the viewport.
    Rectangle v = view_bounds();
    float m = 256*zoom_scale(g->camera.zoom);
    return visible_homes(g,art,(Rectangle){v.x-m,v.y-m,v.width+2*m,v.height+2*m});
}

void free_home_view(HomeView view)
{
    free(view.items);
}

static FishPose animation(const Game *g, const CityHome *h, float *phase)
{
    if (h->wish.eating > 0) {
        *phase = (CIVILIAN_MEAL_TICKS-h->wish.eating+g->clock.remainder)/CIVILIAN_MEAL_TICKS;
        return recipe_drink(h->wish.previous) ? FISH_SIP : FISH_EAT;
    }
    if (h->phase == HOUSE_ENTER || h->phase == HOUSE_EXIT) {
        *phase = door_progress(h);
        return FISH_ENTER;
    }
    if (h->next.x != h->cell.x || h->next.y != h->cell.y) {
        *phase = (h->elapsed+g->clock.remainder)/HOUSE_STEP;
        return FISH_WALK;
    }
    *phase = ((g->clock.ticks+h->appearance)%(3*SIM_HZ)+g->clock.remainder)/(3*SIM_HZ);
    return FISH_WAIT;
}

bool civilian_hit(const Game *g, const Art *art, HomeSprite s, Vector2 point)
{
    if (!s.home || !s.fish || s.opacity*255 < 48 || !CheckCollisionPointRec(point,s.box)) return false;
    // Sample the same frame and direction as the renderer, including
    // transparent spaces between fins and legs.
    const CityHome *h = s.home;
    float phase;
    FishPose pose = animation(g,h,&phase);
    const unsigned char *mask = art->civilian_masks[civilian_sheet(h->look)];
    if (mask) {
        Rectangle src = civilian_frame(h->look,pose,phase);
        int x = (int)((point.x-s.box.x)*src.width/s.box.width);
        int y = (int)((point.y-s.box.y)*src.height/s.box.height);
        if (x < 0 || y < 0 || x >= src.width || y >= src.height) return false;
        if (h->left) x = (int)src.width-1-x;
        return civilian_mask_hit(mask,(int)src.x+x,(int)src.y+y);
    }
    Vector2 lip = civilian_mouth(s.box,h->look,h->left,pose,phase);
    float dx = (point.x-lip.x)*53/s.box.width*(h->left ? -1 : 1);
    float dy = (point.y-lip.y)*78/s.box.height;
    float u = (dx+16)/21, v = (dy+7)/17;
    if (u*u+v*v <= 1) return true;
    float x = (point.x-s.box.x)*53/s.box.width;
    float y = (point.y-s.box.y)*78/s.box.height;
    return y >= 32 && fabsf(x-26.5f) <= (y < 60 ? 17 : 12);
}

static void icon(Texture2D tex, Vector2 p, float r, Color tint)
{
    if (!tex.id || r <= 0) return;
    Rectangle src = {0,0,tex.width,tex.height}, dst = {p.x-r,p.y-r,2*r,2*r};
    DrawTexturePro(tex,src,dst,(Vector2){0},0,tint);
}

static float ramp(float f, float start, float end)
{
    float t = fminf(1,fmaxf(0,(f-start)/(end-start)));
    return t*t*(3-2*t);
}

static void meal(const Art *art, HomeSprite s, FishPose pose, float phase)
{
    const CityHome *h = s.home;
    float f = phase*CIVILIAN_MEAL_TICKS, z = s.box.height/78;
    float side = h->left ? -1 : 1;
    if (f >= 26) {
        float rise = ramp(f,26,43), pop = ramp(f,26,32)+.16f*sinf(PI*rise);
        Color tint = Fade(WHITE,s.opacity*(1-ramp(f,43,CIVILIAN_MEAL_TICKS)));
        float anchor = civilian_foot(h->look,h->left).x;
        Vector2 p = {s.box.x+s.box.width*anchor-3*z,s.box.y-(8+16*rise)*z};
        icon(art->ui[UI_HEART],p,13*z*pop,tint);
        p.x += 14*z;
        p.y += 6*z;
        icon(art->ui[UI_COINS],p,8*z*ramp(f,30,36),tint);
    }

    bool sip = pose == FISH_SIP;
    int food = h->wish.previous;
    if (f >= (sip ? 30 : 21) || (unsigned)food >= FOOD_COUNT) return;
    Texture2D tex = art->food[food];
    if (!tex.id) return;

    // Lift from just outside the fins. Keep the bite edge or straw tip at
    // the moving lip as the food turns and shrinks, in either facing.
    Vector2 lip = civilian_mouth(s.box,h->look,h->left,pose,phase);
    float approach = 1-ramp(f,0,sip ? SIP_TICK : 4.5f);
    float x = 16*approach, y = 9*approach, angle = 12*approach;
    float tip = .32f, size, alpha = s.opacity;
    if (sip) {
        tip = food == KELP_SHAKE ? .22f : food == ORANGE_NUT ? 0 : food == SALTY_BANANA ? .11f :
              food == CITRUS_SLURVEY ? .17f : .21f;
        float lower = ramp(f,24,30);
        angle -= 5*(ramp(f,5,10)-ramp(f,10,15)+ramp(f,15,20)-ramp(f,20,25));
        y += 14*lower;
        alpha *= 1-lower;
        size = 35-10*lower;
    } else {
        float chew = ramp(f,6,10)-ramp(f,11,17);
        x += 5*chew;
        y += 8*chew;
        angle += 14*chew;
        size = (29-10*ramp(f,5,8))*(1-ramp(f,17,21));
    }
    size *= z;
    float scale = size/fmaxf(tex.width,tex.height);
    Rectangle src = {0,0,(sip ? -side : side)*tex.width,tex.height};
    Rectangle dst = {lip.x+side*z*x,lip.y+z*y,tex.width*scale,tex.height*scale};
    Vector2 pivot = {dst.width*.5f-side*tip*size,dst.height*.5f-(sip ? .44f : .16f)*size};
    DrawTexturePro(tex,src,dst,pivot,side*angle,Fade(WHITE,alpha));
}

void civilian_pose(const Game *g, const Art *art, HomeSprite s, bool mask)
{
    if (!s.home || !s.fish) return;
    const CityHome *h = s.home;
    float phase;
    FishPose pose = animation(g,h,&phase);
    if (!mask && (s.foreground || (g->house_hover == h->id && g->fish_hover))) {
        Vector2 anchor = civilian_foot(h->look,h->left);
        Vector2 p = {s.box.x+s.box.width*anchor.x,s.box.y+s.box.height*anchor.y};
        float r = s.box.width*.52f;
        DrawEllipseV(p,r,r*.35f,Fade(GOLD,.44f*s.opacity));
        DrawEllipseLinesV(p,r,r*.35f,Fade(GOLD,s.opacity));
    }
    Color tint = Fade(WHITE,s.opacity);
    if (mask) draw_civilian(art,s.box,h->look,h->left,pose,phase,tint);
    else draw_home_fish(art,s.box,h,h->left,pose,phase,tint);
    if (pose == FISH_EAT || pose == FISH_SIP) meal(art,s,pose,phase);
}

// Keep the coin pick target on its roof throughout the little bob.
static float rent_marker(const Game *g, HomeView view, HomeSprite s, Vector2 *center)
{
    if (!s.home || s.fish || s.home->construction || s.home->rent || g->tool != BROWSE) return 0;
    float radius = rent_radius(g);
    *center = rent_center(s,radius);
    // Keep every foreground recipient clear of a neighbor's coin.
    for (size_t i = view.count; i && view.items[i-1].foreground; --i) {
        HomeSprite other = view.items[i-1];
        if ((other.fish || other.home != s.home) && CheckCollisionCircleRec(*center,radius+5,other.box)) return 0;
    }
    return radius;
}

bool rent_hit(const Game *g, HomeView view, HomeSprite s, Vector2 point)
{
    Vector2 p;
    float r = rent_marker(g,view,s,&p);
    return r && CheckCollisionPointCircle(point,p,r+3);
}

void draw_rents(const Game *g, const Art *art, HomeView view)
{
    Color tint = bubble_tint(g->sky_ticks);
    Color sea = ColorTint((Color){10,56,89,255},tint);
    Color rim = ColorTint((Color){255,206,84,255},tint);
    for (size_t i = 0; i < view.count; ++i) {
        HomeSprite s = view.items[i];
        Vector2 p;
        float r = rent_marker(g,view,s,&p);
        if (!r || !CheckCollisionCircleRec(p,r+5,view_bounds())) continue;
        bool hot = g->house_hover == s.home->id && !g->fish_hover;
        p.y += 2*sinf((g->clock.ticks%(SIM_HZ*3)+g->clock.remainder)*2*PI/(SIM_HZ*3)
                      +s.home->appearance%37);
        if (hot) r += 2;
        DrawCircleV(p,r+2,sea);
        DrawCircleV(p,r,hot ? WHITE : rim);
        DrawCircleV(p,r-3,ColorTint((Color){34,187,190,255},tint));
        icon(art->ui[UI_BUBBLE],p,r-3,tint);
        icon(art->ui[UI_COINS],p,r*.70f,tint);
    }
}
