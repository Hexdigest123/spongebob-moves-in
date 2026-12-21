#ifndef TOWN_RENDER_HOMES_H
#define TOWN_RENDER_HOMES_H

#include "game.h"
#include "core/housing.h"
#include "render/shadows.h"

// Both a pedestrian and their building select the same permanent address.
CityId pick_house(const Game *g, const Art *art, Vector2 point, bool *fish);
Vector2 civilian_position(const CityHome *home);

// A frame borrows the visible addresses from City. The house and its walker
// have independent bounds and depth keys; either can be far off camera.
typedef struct {
    const CityHome *home;
    Rectangle box;
    double depth; // Twice the sum of the feet's grid coordinates, like object_depth().
    float opacity;
    bool fish, foreground;
} HomeSprite;

typedef struct {
    HomeSprite *items;
    size_t count;
} HomeView;

static inline Object home_object(const CityHome *h)
{
    return (Object){city_house_kind(h->id),h->at.x,h->at.y};
}

static inline bool before_lot(HomeSprite s, int64_t depth)
{
    // At a tie, pedestrians precede buildings and Story lots precede houses.
    return !s.foreground && (s.depth < depth || (s.depth == depth && s.fish));
}

static inline bool located_house(const Game *g, const CityHome *h)
{
    return !g->house_follow && g->house_highlight > 0 && g->house_selected == h->id;
}

static inline int home_light_phase(const CityHome *h)
{
    // A small stable seed for the dusk animation, never a Town array index.
    return (int)(h->id % 65536);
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
