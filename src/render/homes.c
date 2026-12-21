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
    if (x->depth != y->depth) return x->depth < y->depth ? -1 : 1;
    if (x->fish != y->fish) return x->fish ? -1 : 1;
    return (x->home->id > y->home->id) - (x->home->id < y->home->id);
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

HomeView visible_homes(const Game *g, const Art *art, Rectangle area)
{
    HomeView view = {0};
    if (g->mode != STORY || !g->city) return view;
    size_t count = city_home_count(g->city), capacity = 0;
    float z = zoom_scale(g->camera.zoom);
    for (size_t i = 0; i < count; ++i) {
        const CityHome *h = city_home(g->city,i);
        if (g->tool != PLACE || g->house_moving != h->id) {
            Rectangle box = object_box(g,art,home_object(h),h->facing);
            double depth = 2*((double)h->at.x+h->at.y+1); // Center of the 2x2 lot.
            HomeSprite house = {h,box,depth,1,false,located_house(g,h)};
            if (CheckCollisionRecs(box,area) && !append(&view,&capacity,house)) break;
        }
        if (h->construction || h->phase == HOUSE_SITE || h->phase == HOUSE_INSIDE) continue;
        float opacity = 1;
        if (h->phase == HOUSE_ENTER || h->phase == HOUSE_EXIT) opacity -= door_progress(h);
        if (opacity <= 0) continue;
        Vector2 pos = civilian_position(h);
        Vector2 feet = cell_screen(g->camera,pos.x,pos.y);
        float scale = z*(.52f+.48f*opacity);
        Rectangle box = {feet.x-26.5f*scale,feet.y-78*scale,53*scale,78*scale};
        bool following = g->house_follow == h->id;
        if (following) opacity = fmaxf(.5f,opacity);
        HomeSprite fish = {h,box,2*((double)pos.x+pos.y),opacity,true,following};
        if (CheckCollisionRecs(box,area) && !append(&view,&capacity,fish)) break;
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

bool civilian_hit(const Game *g, HomeSprite s, Vector2 point)
{
    if (s.opacity*255 < 48 || !CheckCollisionPointRec(point,s.box)) return false;
    // The figure is vector art. Track its moving head by the lip socket,
    // narrowing the target below the shirt so empty corners click through.
    const CityHome *h = s.home;
    float phase;
    FishPose pose = animation(g,h,&phase);
    Vector2 lip = civilian_mouth(s.box,h->appearance,h->left,pose,phase);
    float dx = (point.x-lip.x)*53/s.box.width*(h->left ? -1 : 1);
    float dy = (point.y-lip.y)*78/s.box.height;
    float u = (dx+16)/21, v = (dy+7)/17;
    if (u*u+v*v <= 1) return true;
    float x = (point.x-s.box.x)*53/s.box.width;
    float y = (point.y-s.box.y)*78/s.box.height;
    return y >= 32 && fabsf(x-26.5f) <= (y < 60 ? 17 : 12);
}

void civilian_pose(const Game *g, HomeSprite s, bool mask)
{
    const CityHome *h = s.home;
    float phase;
    FishPose pose = animation(g,h,&phase);
    if (!mask && (s.foreground || (g->house_hover == h->id && g->fish_hover))) {
        Vector2 p = {s.box.x+s.box.width*.5f,s.box.y+s.box.height};
        float r = s.box.width*.52f;
        DrawEllipseV(p,r,r*.35f,Fade(GOLD,.44f*s.opacity));
        DrawEllipseLinesV(p,r,r*.35f,Fade(GOLD,s.opacity));
    }
    draw_civilian(s.box,h->appearance,h->left,pose,phase,Fade(WHITE,s.opacity));
}

// Keep the coin pick target on its roof throughout the little bob.
static float rent_marker(const Game *g, HomeView view, HomeSprite s, Vector2 *center)
{
    if (s.fish || s.home->construction || s.home->rent || g->tool != BROWSE) return 0;
    float radius = fminf(28,27*zoom_scale(g->camera.zoom));
    *center = (Vector2){s.box.x+s.box.width*.5f,s.box.y-radius-8};
    // Let a tracked walker pass in front of a neighbor's coin as well.
    HomeSprite front = view.items[view.count-1];
    if (front.foreground && CheckCollisionCircleRec(*center,radius+5,front.box)) return 0;
    return radius;
}

bool rent_hit(const Game *g, HomeView view, HomeSprite s, Vector2 point)
{
    Vector2 p;
    float r = rent_marker(g,view,s,&p);
    return r && CheckCollisionPointCircle(point,p,r+3);
}

static void icon(Texture2D tex, Vector2 p, float r, Color tint)
{
    if (!tex.id) return;
    Rectangle src = {0,0,tex.width,tex.height}, dst = {p.x-r,p.y-r,2*r,2*r};
    DrawTexturePro(tex,src,dst,(Vector2){0},0,tint);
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
