#ifndef TOWN_RENDER_HOMES_H
#define TOWN_RENDER_HOMES_H

#include "game.h"
#include "core/housing.h"
#include "render/shadows.h"

// Buildings return the permanent home or branch ID. Pedestrians select their home.
CityId pick_house(const Game *g, const Art *art, Vector2 point, bool *fish);
Vector2 civilian_position(const CityHome *home);

// The street, placement ghost and night pass share a single upright inscription.
typedef struct {
    Vector2 center;
    float scale; // Includes zoom and the space available on this shop.
    float max_width; // Width before scaling, including the two screws.
    int kind, number; // Zero until another address is purchased.
    const CityBranch *branch;
} ShopBadge;
ShopBadge shop_plate(int kind, int number, Rectangle box, int facing, float scale);
ShopBadge shop_badge(const Game *g, int kind, Rectangle box, int facing,
                     const CityBranch *branch, bool preview);
void draw_shop_badge(const Game *g, const Art *art, ShopBadge badge, Color tint, bool lights_only);

// The two atlas rows (lit numeral and opening ribbon) belong to this address only.
static inline bool grill_marquee(const CityBranch *b)
{
    return b && b->station == GRILL && b->number == 2;
}

// A frame borrows one of home or branch per sprite. Only homes have walkers,
// with independent bounds and depth keys; either can be far off camera.
typedef struct {
    const CityHome *home;
    const CityBranch *branch;
    Rectangle box;
    double depth; // Twice the sum of the feet's grid coordinates, like object_depth().
    float opacity;
    bool fish, foreground;
} HomeSprite;

typedef struct {
    HomeSprite *items;
    size_t count;
} HomeView;

// The street, hit test and night pass use the same construction sign.
Rectangle home_barricade(const Game *g, HomeSprite s, ShopBadge badge);
void draw_site_timer(const Art *art, Rectangle sign, int ticks, bool builder, bool queued, float opacity);

static inline Object home_object(const CityHome *h)
{
    return (Object){city_house_kind(h->id),h->at.x,h->at.y};
}

static inline Object branch_object(const CityBranch *b)
{
    return (Object){chain_kind(b->station),b->at.x,b->at.y};
}

static inline CityId home_sprite_id(HomeSprite s)
{
    return s.branch ? s.branch->id : s.home ? s.home->id : 0;
}

static inline Object home_sprite_object(HomeSprite s)
{
    return s.branch ? branch_object(s.branch) : home_object(s.home);
}

static inline int home_sprite_facing(HomeSprite s)
{
    return s.branch ? s.branch->facing : s.home->facing;
}

// The work queue compares the live timer's address, not its value.
static inline const int *home_sprite_timer(HomeSprite s)
{
    return s.branch ? &s.branch->construction : &s.home->construction;
}

static inline bool before_lot(HomeSprite s, int64_t depth)
{
    // At a tie, pedestrians precede buildings and Story lots precede houses.
    return !s.foreground && (s.depth < depth || (s.depth == depth && s.fish));
}

static inline bool located_address(const Game *g, CityId id)
{
    return id && !g->house_follow && g->house_highlight > 0 && g->house_selected == id;
}

HomeView visible_homes(const Game *g, const Art *art, Rectangle area);
HomeView scene_homes(const Game *g, const Art *art);
void free_home_view(HomeView view);
void civilian_pose(const Game *g, const Art *art, HomeSprite s, bool mask);
bool civilian_hit(const Game *g, const Art *art, HomeSprite s, Vector2 point);
bool home_sprite_hit(const Game *g, const Art *art, HomeSprite s, Vector2 point);
bool rent_hit(const Game *g, HomeView view, HomeSprite s, Vector2 point);
void draw_rents(const Game *g, const Art *art, HomeView view);
void draw_home_blockers(const Game *g, const Art *art, HomeView view, Rectangle area, int index);
void draw_scene_lighting(const Game *g, const Art *art, HomeView view);
void draw_scene_shadows(Shadows *field, const Game *g, const Art *art, HomeView view);

#endif
