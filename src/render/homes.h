#ifndef TOWN_RENDER_HOMES_H
#define TOWN_RENDER_HOMES_H

#include "game.h"
#include "core/housing.h"
#include "core/patchy_town.h"
#include "core/pennants.h"
#include "render/rides.h"
#include "render/shadows.h"

// Return the permanent home, branch or pennant ID. Pedestrians select their home.
CityId pick_house(const Game *g, const Art *art, Vector2 point, bool *fish);
Vector2 civilian_position(const CityHome *home);

static inline bool has_city_sprites(const Game *g)
{
    return g->mode == STORY && g->city &&
           (city_home_count(g->city) || city_branch_count(g->city) || city_pennant_count(g->city));
}

// Footprint selection and scenery clipping share the same City occupants.
// Original Story lots are also in city_at(), but use their Town indices.
static inline CityId city_sprite_at(const City *city, Cell cell)
{
    CityId id = city_at(city,cell);
    if (!id) return 0;
    if (city_address(city,id) || city_location(city,id)) return id;
    const CityPennant *p = city_pennant_by_id(city,id);
    return p && p->placed ? id : 0;
}

// The street, placement ghost and night pass share a single upright inscription.
typedef struct {
    Vector2 center;
    float scale; // Includes zoom and the space available on this shop.
    float max_width; // Width before scaling, including the two screws.
    int kind, number; // Zero until another address is purchased.
    const CityBranch *branch;
} ShopBadge;
// All single digits fit the same enamel plate. The shake porthole and
// longer numbers still need the full mount reserved on each shop.
enum { SINGLE_PLATE_WIDTH = 36 };
static inline float shop_plate_limit(ShopBadge badge)
{
    return badge.kind != KELPSHAKE && badge.number < 10 ? SINGLE_PLATE_WIDTH : badge.max_width;
}
ShopBadge shop_plate(int kind, int number, Rectangle box, int facing, float scale);
ShopBadge shop_badge(const Game *g, int kind, Rectangle box, int facing,
                     const CityBranch *branch, bool preview);
Rectangle shop_number_box(const Game *g, int kind, Rectangle box, int facing,
                          const CityBranch *branch, float *plate_width);
void draw_shop_badge(const Game *g, const Art *art, ShopBadge badge, Color tint, bool lights_only);

// The two atlas rows (lit numeral and opening ribbon) belong to this address only.
static inline bool grill_marquee(const CityBranch *b)
{
    return b && b->station == GRILL && b->number == 2;
}

enum { RENT_RISE = 60 }; // Extra reach above the roof when avoiding a shop number.

// A frame borrows one City record per sprite. Only homes have walkers,
// with independent bounds and depth keys; either can be far off camera.
typedef struct {
    const CityHome *home;
    const CityBranch *branch;
    const CityPennant *pennant;
    const Ride *ride;
    const PatchyThing *thing; // In Patchy's town everything but the rides.
    int walker; // Resident + 1 on his streets.
    Rectangle box;
    Vector2 rent_offset;
    double depth; // Twice the sum of the feet's grid coordinates, like object_depth().
    float opacity;
    bool fish, foreground, rear_pennant;
} HomeSprite;

typedef struct {
    HomeSprite *items;
    size_t count;
} HomeView;

// The street, hit test and night pass use the same construction sign.
Rectangle home_barricade(const Game *g, HomeSprite s, ShopBadge badge);
void draw_site_timer(const Game *g, const Art *art, Rectangle sign, int ticks, int target, bool queued, float opacity);

static inline Object home_object(const CityHome *h)
{
    return (Object){city_house_kind(h->id),h->at.x,h->at.y};
}

static inline Object branch_object(const CityBranch *b)
{
    return (Object){chain_kind(b->station),b->at.x,b->at.y};
}

// Tells things at the same depth apart: the one farther left comes first.
static inline CityId thing_id(int x, int y) { return 1+PATCHY_SIDE*(CityId)x+y; }

static inline CityId home_sprite_id(HomeSprite s)
{
    if (s.thing) return thing_id(s.thing->x,s.thing->y);
    if (s.walker) return thing_id(PATCHY_SIDE,s.walker);
    if (s.pennant) return s.pennant->id;
    if (s.ride) return s.ride->id;
    return s.branch ? s.branch->id : s.home ? s.home->id : 0;
}

// Not for rides, which have no catalog kind. A picture in Patchy's town has a negative one.
static inline Object home_sprite_object(HomeSprite s)
{
    if (s.thing) return (Object){s.thing->kind,s.thing->x,s.thing->y};
    if (s.pennant) return (Object){FESTIVAL_PENNANTS,s.pennant->at.x,s.pennant->at.y};
    return s.branch ? branch_object(s.branch) : home_object(s.home);
}

static inline int home_sprite_facing(HomeSprite s)
{
    if (s.thing) return s.thing->flipped;
    if (s.pennant) return s.pennant->facing;
    return s.branch ? s.branch->facing : s.home->facing;
}

// Only buildings have a construction timer. The work queue needs its live address.
static inline const int *home_sprite_timer(HomeSprite s)
{
    static const int finished;
    if (s.thing) return s.thing->kind >= 0 ? &finished : NULL;
    if (s.branch) return &s.branch->construction;
    return s.home && !s.fish ? &s.home->construction : NULL;
}

static inline bool before_lot(HomeSprite s, int64_t depth)
{
    // At a tie: walkers, rear pennants, Story lots, City buildings, front pennants.
    return !s.foreground && (s.depth < depth || (s.depth == depth && (s.fish || s.rear_pennant)));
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
