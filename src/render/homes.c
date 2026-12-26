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

static bool clear_of_numbers(Vector2 p, float r, const Rectangle *plates, int count)
{
    for (int i = 0; i < count; ++i) {
        Rectangle b = plates[i];
        if (p.x+r >= b.x && p.x-r <= b.x+b.width && CheckCollisionCircleRec(p,r,b)) return false;
    }
    return true;
}

// Include originals whose other addresses are offscreen. The pointer view
// can be much smaller than the scene, so allow room for the whole search.
enum { MAX_NUMBERS = BRANCH_LIMIT*STATION_COUNT };
static int rent_numbers(const Game *g, const Art *art, Rectangle area, Rectangle *plates)
{
    bool numbered[KIND_COUNT] = {0};
    int count = 0;
    float m = 256*zoom_scale(g->camera.zoom)+RENT_RISE;
    area = (Rectangle){area.x-m,area.y-m,area.width+2*m,area.height+2*m};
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
        Rectangle plate = shop_number_box(g,o.kind,box,facing,b);
        if (plate.width) plates[count++] = plate;
    }
    return count;
}

// Include the rim, hover growth and bob. Only project shops when rent is
// due in this view. Only search when the usual position covers a number.
static void place_rents(const Game *g, const Art *art, HomeView view, Rectangle area)
{
    Rectangle plates[MAX_NUMBERS], nearby[MAX_NUMBERS];
    int count = -1;
    float r = rent_radius(g);
    for (size_t i = 0; i < view.count; ++i) {
        HomeSprite *s = &view.items[i];
        if (s->fish || s->home->rent || s->home->construction) continue;
        if (count < 0) count = rent_numbers(g,art,area,plates);
        if (!count) return;
        Vector2 p = rent_center(*s,r);
        if (clear_of_numbers(p,r+6,plates,count)) continue;
        // Keep only signs that reach this roof's width. Try the nearest
        // clear point over the house, preferring to move toward its roof.
        int n = 0;
        for (int j = 0; j < count; ++j) {
            Rectangle b = plates[j];
            if (b.x <= s->box.x+s->box.width+r+6 && b.x+b.width >= s->box.x-r-6) nearby[n++] = b;
        }
        float best = INFINITY;
        for (float dy = 0; dy <= s->box.height && dy*dy < best; dy += 6) {
            for (float dx = 0; dx <= s->box.width*.5f && dx*dx+dy*dy < best; dx += 6) {
                Vector2 offsets[] = {{dx,dy},{-dx,dy},{dx,-dy},{-dx,-dy}};
                for (int k = 0; k < 4; ++k) {
                    Vector2 d = offsets[k];
                    if (d.y < -RENT_RISE || !clear_of_numbers((Vector2){p.x+d.x,p.y+d.y},r+6,nearby,n))
                        continue;
                    s->rent_offset = d;
                    best = dx*dx+dy*dy;
                    break;
                }
            }
        }
    }
}

HomeView visible_homes(const Game *g, const Art *art, Rectangle area)
{
    HomeView view = {0};
    if (g->mode != STORY || !g->city) return view;
    size_t count = city_home_count(g->city), capacity = 0;
    float z = zoom_scale(g->camera.zoom);
    // Both the house and any shifted coin stay in the same 2x2 lot's
    // sprite column. Skip distant columns before building the full sprite.
    float half = 0;
    for (int k = CIVILIAN_HOME; k <= CIVILIAN_LAST; ++k) half = fmaxf(half,catalog[k].width*z*.5f);
    for (size_t i = 0; i < count; ++i) {
        const CityHome *h = city_home(g->city,i);
        float x = cell_screen(g->camera,h->at.x+.5,h->at.y+.5).x;
        if (x+half >= area.x && x-half <= area.x+area.width && (g->tool != PLACE || g->house_moving != h->id) &&
            !append_object(g,art,area,&view,&capacity,(HomeSprite){.home=h})) break;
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
    if (count && view.count && g->tool == BROWSE) place_rents(g,art,view,area);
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
