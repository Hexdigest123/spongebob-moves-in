#include "game.h"
#include "core/city.h"
#include "core/scenery.h"
#include "platform/wall_clock.h"
#include "render/outfit_art.h"
#include "render/shadows.h"

#include <math.h>

static float range(Jelly *j, float low, float high)
{
    uint32_t x = j->random;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    j->random = x;
    return low + (high-low) * ((x >> 8) / 16777216.f);
}

static Cell ground_cell(Vector2 p)
{
    return (Cell){(int)floorf(p.x+.5f), (int)floorf(p.y+.5f)};
}

static bool choose_home(const Game *g, uint32_t roll, Cell *home)
{
    // Sample the live parcel list directly, including land west and north of
    // zero. Sandbox and standalone Story sessions only have the original grid.
    const City *city = g->mode == STORY ? g->city : NULL;
    Cell original[MAP_PARCELS];
    size_t count = city_parcel_count(city);
    if (!city) {
        for (int id = 0; id < MAP_PARCELS; ++id) {
            Cell p = parcel_origin(id);
            if (town_land(g,p)) original[count++] = p;
        }
    }

    // Skip occupied homes, including the departing visitor's. Even the
    // starter town has four parcels, so at most four probes are needed.
    size_t index = ((uint64_t)roll * count) >> 32;
    for (size_t n = 0; n < count; ++n) {
        Cell p;
        if (city) {
            if (!city_parcel_origin(city,index,&p)) return false;
        } else p = original[index];
        bool busy = false;
        for (int i = 0; i < TOWN_JELLIES; ++i) {
            const Jelly *other = &g->jellies.swimmers[i];
            if (other->random && other->home.x == p.x && other->home.y == p.y) busy = true;
        }
        if (!busy) {
            *home = p;
            return true;
        }
        index = (index+1)%count;
    }
    return false;
}

static void spawn(Game *g, Jelly *j)
{
    // Each arrival starts its own motion stream. Extra navigation rolls near
    // a land boundary cannot change future colors or lifetimes.
    JellySchool *school = &g->jellies;
    uint32_t seed = cell_hash((int)school->seed,(int)++school->arrivals);
    Cell home;
    if (!choose_home(g,seed,&home)) {
        *j = (Jelly){0};
        return;
    }
    *j = (Jelly){.home=home,.random=seed | 1u};
    j->position.x = home.x + range(j, 2, 6);
    j->position.y = home.y + range(j, 2, 6);
    j->width = range(j, 28, 38);
    j->height = range(j, 55, 81);
    j->phase = range(j, 0, 2*PI);
    j->pulse = range(j, 3.6f, 5.2f);
    j->palette = jelly_palette((unsigned)range(j,0,1000));
    j->lifetime = (int)range(j,50*SIM_HZ,110*SIM_HZ);
    j->target = j->position;
}

static void destination(const Game *g, Jelly *j)
{
    // Overlapping ranges allow excursions across purchased boundaries without
    // gradually emptying out the center of a large town.
    Cell home = j->home;
    for (int attempt = 0; attempt < 8; ++attempt) {
        Vector2 p;
        p.x = home.x + range(j, -2, DAY_EDGE+1);
        p.y = home.y + range(j, -2, DAY_EDGE+1);
        if (hypotf(p.x-j->position.x, p.y-j->position.y) > 2 && town_land(g,ground_cell(p))) {
            j->target = p;
            return;
        }
    }
    j->target = (Vector2){home.x+4, home.y+4};
}

static void swim(const Game *g, Jelly *j)
{
    if (hypotf(j->target.x-j->position.x,j->target.y-j->position.y) < .5f) {
        destination(g,j);
        j->left = 0;
    }
    if (!j->left) {
        float choice = range(j,0,1);
        if (choice < .22f && j->speed > 0) {
            j->speed = 0;
            j->left = (int)range(j, .6f*SIM_HZ, 2.2f*SIM_HZ);
        } else if (choice < .68f) {
            j->speed = range(j,.32f,.68f);
            j->left = (int)range(j, 1.4f*SIM_HZ, 3.6f*SIM_HZ);
        } else {
            j->speed = range(j,1.05f,1.65f);
            j->left = (int)range(j, .7f*SIM_HZ, 1.7f*SIM_HZ);
        }
    }
    --j->left;

    // Ease through turns and coast between contractions, even into a rest.
    j->phase += j->pulse * (.65f + .46f*j->speed) / SIM_HZ;
    if (j->phase >= 2*PI) j->phase -= 2*PI;
    Vector2 d = {j->target.x-j->position.x, j->target.y-j->position.y};
    float thrust = j->speed * (1 + .65f*cosf(j->phase)) / fmaxf(hypotf(d.x,d.y),1);
    float sway = .15f*sinf(j->phase);
    j->velocity.x += ((d.x-d.y*sway)*thrust-j->velocity.x) * (4.f/SIM_HZ);
    j->velocity.y += ((d.y+d.x*sway)*thrust-j->velocity.y) * (4.f/SIM_HZ);
    Vector2 p = {j->position.x+j->velocity.x/SIM_HZ, j->position.y+j->velocity.y/SIM_HZ};
    if (town_land(g,ground_cell(p))) j->position = p;
    else destination(g,j); // Inertia or a shortcut across an unowned corner.
}

void jelly_step(Game *g, int ticks)
{
    if (ticks <= 0) return;
    JellySchool *school = &g->jellies;
    if (!school->seed) {
        // Sandbox has no walk seed. Seed once without consuming any game RNG.
        school->seed = g->walk_seed;
        if (!school->seed) {
            struct timespec now = {0};
            wall_time(&now);
            school->seed = ((uint32_t)now.tv_sec ^ (uint32_t)now.tv_nsec) | 1u;
        }
    }
    // Handoffs share the available parcels. Process them in tick order even
    // when several ticks arrive in one frame.
    for (int t = 0; t < ticks; ++t) {
        for (int id = 0; id < TOWN_JELLIES; ++id) {
            Jelly *j = &school->swimmers[id];
            if (++j->age >= j->lifetime) spawn(g,j);
            if (j->random) swim(g,j);
        }
    }
}

float jelly_opacity(const Jelly *j)
{
    // Both sides of the handoff are invisible, including the ground shadow.
    float edge = fminf(j->age,j->lifetime-1-j->age);
    float t = fminf(1,fmaxf(0,edge)/(2*SIM_HZ));
    return t*t*(3-2*t);
}

static float visibility(const Game *g, Vector2 center, float size)
{
    float alpha = .95f;
    if (g->mode != STORY) return alpha;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!day_present(&g->day,i) || g->day.visits[i] > 0 || (day_away(&g->day,i) && !heading_home(g,i))) continue;
        Rectangle box = resident_shape(g,i,resident_box(g,i));
        float dx = fabsf(center.x-box.x-box.width*.5f) - box.width*.5f;
        float dy = fabsf(center.y+size*.4f-box.y-box.height*.5f) - box.height*.5f;
        float gap = fmaxf(dx-size*.3f,dy-size*.6f);
        alpha = fminf(alpha,.13f+.82f*fmaxf(0,gap)/size);
    }
    return alpha;
}

int ambient_jelly_limit(const Game *g)
{
    // Activities can start between ticks. Give them priority at draw time,
    // without pausing, replacing or rerolling the ambient visitors.
    int slots = TOWN_JELLIES - (g->jelly_release > 0);
    if (g->mode == STORY) {
        for (int i = 0; i < TRIP_COUNT; ++i) {
            FishingTrip trip = g->day.trips[i];
            if (trip.ticks > 0 && !trip.fields) --slots;
        }
        if (g->day.leash.kind == LEASH_JELLY && g->day.leash.ticks > 0) --slots;
    }
    return slots > 0 ? slots : 0;
}

void draw_jellies(const Game *g, const Shadows *shadows)
{
    Rectangle view = view_bounds();
    float z = zoom_scale(g->camera.zoom);
    int limit = ambient_jelly_limit(g);
    for (int id = 0; id < limit; ++id) {
        const Jelly *j = &g->jellies.swimmers[id];
        if (!j->random) continue;
        Vector2 ground = cell_screen(g->camera,j->position.x,j->position.y);
        float size = z*j->width;
        float lift = j->height + 5*sinf(j->phase);
        Vector2 center = {ground.x, ground.y-z*lift};
        if (center.x < view.x-size || center.x > view.x+view.width+size ||
            ground.y < view.y-size || center.y > view.y+view.height+size) continue;
        float alpha = jelly_opacity(j)*visibility(g,center,size);
        if (town_at(&g->town,footprints,ground_cell(j->position)) < 0) {
            float r = size*(.58f-.002f*lift);
            DrawEllipseV(ground,r,r*.41f,(Color){43,81,91,(unsigned char)(24*alpha)});
            DrawEllipseV(ground,r*.7f,r*.28f,(Color){43,81,91,(unsigned char)(14*alpha)});
        }
        float angle = 13*(j->velocity.x-j->velocity.y) + 3*cosf(j->phase);
        draw_shaded_jelly(center,size,angle,j->phase,j->palette,alpha,shade_at(shadows,ground,z*lift));
    }
}
