#include "render/shadows.h"
#include "render/carnival.h"
#include "render/homes.h"
#include "render/lighting.h"
#include "render/patchy.h"

#include <math.h>
#include <rlgl.h>
#include <stdlib.h>

static bool solid(int kind)
{
    return catalog_rotatable(kind) ||
           (kind >= WISHING_WELL && kind <= JUKEBOX && kind != GLOVE_BALLOON) || carnival_kind(kind);
}

// Keep the roof line, fins and chimneys in a small soft alpha silhouette.
// The texture is made once from the same artwork used for picking.
Image shadow_mask(int kind, Image image)
{
    return solid(kind) ? soft_shadow(image) : (Image){0};
}

Image soft_shadow(Image image)
{
    if (!image.data) return (Image){0};
    Image soft = ImageCopy(image);
    if (!soft.data) return soft;
    ImageResize(&soft,72,72);
    ImageResizeCanvas(&soft,88,88,8,8,BLANK);
    ImageBlurGaussian(&soft,3);
    return soft;
}

static void draw_cast(CastShadow s, const Art *art)
{
    const Color shade = Fade((Color){10,19,58,255},s.opacity);
    if (s.ride) {
        draw_ride_shadow(art,s.ride,s.foot,s.direction,s.height,s.length,shade);
        return;
    }
    if (carnival_live(s.kind)) {
        draw_carnival_shadow(art,s,shade);
        return;
    }
    Texture2D texture = (s.facing & 2) ? art->rear_shadow[s.kind] : art->shadow[s.kind];
    Rectangle src = {0,0,texture.width,texture.height};
    float anchor = catalog[s.kind].anchor, across = foot_across(s.kind,s.facing);
    if (s.picture) {
        const PatchyPicture *p = &patchy_town.pictures[s.picture-1];
        texture = art->patchy_shadows;
        src = patchy_shadow_cell(s.picture-1);
        anchor = p->anchor;
        across = .5f+((s.facing & 1) ? -p->foot : p->foot);
    }
    if (!texture.id) return;
    if (s.facing & 1) src.width *= -1;
    float scale = 88.f/72, height = s.length/anchor;
    Vector2 pivot = {s.width*(across+(scale-1)*.5f),s.length+height*(scale-1)*.5f};
    rlPushMatrix();
    rlTranslatef(s.foot.x,s.foot.y,0);
    rlScalef(1,.5f,1);
    DrawTexturePro(texture,src,(Rectangle){0,0,s.width*scale,height*scale},pivot,
                   atan2f(s.direction.x,-s.direction.y)*RAD2DEG,shade);
    rlPopMatrix();
}

static void project_shadow(Shadows *field, const Art *overflow, CastShadow s, Vector2 dir, float length, float opacity)
{
    if (opacity < .01f) return;
    s.direction = dir;
    s.length = s.height*length;
    s.opacity = opacity;
    // The sample field for jellyfish is bounded. In a densely packed wide
    // view, send any remaining ground shadows straight to the same pass.
    if (field->count < 3*MAX_OBJECTS) field->casts[field->count++] = s;
    else if (overflow) draw_cast(s,overflow);
}

typedef struct { Vector2 position; float power, range; size_t index; } Source;

static bool caster(const Game *g, HomeView homes, size_t i, Object *object, int *facing)
{
    if (i < (size_t)g->town.count) {
        if ((int)i == g->moving) return false;
        *object = g->town.objects[i];
        *facing = g->town.flipped[i];
    } else {
        HomeSprite entry = homes.items[i-g->town.count];
        const int *timer = home_sprite_timer(entry);
        if (!timer || *timer) return false;
        *object = home_sprite_object(entry);
        *facing = home_sprite_facing(entry);
    }
    return true;
}

// Everything about a shadow but the light.
static bool standing(const Game *g, const Art *art, HomeView homes, size_t i, CastShadow *s)
{
    const HomeSprite *entry = i < (size_t)g->town.count ? NULL : &homes.items[i-g->town.count];
    if (entry && entry->ride) {
        Vector2 foot = ride_ground(g,entry->ride);
        *s = (CastShadow){.foot=foot,.width=entry->box.width,.height=foot.y-entry->box.y,.ride=entry->ride};
        return true;
    }
    const PatchyPicture *p = entry ? home_sprite_picture(g,*entry) : NULL;
    if (p) {
        const Rectangle b = entry->box;
        *s = (CastShadow){.foot={b.x+b.width*home_sprite_across(g,*entry),b.y+b.height*p->anchor},.width=b.width*.96f,.height=b.height*p->anchor,
                          .picture=entry->thing->picture+1,.facing=entry->thing->flipped};
        return true;
    }
    Object o;
    int facing;
    if (!caster(g,homes,i,&o,&facing) || !solid(o.kind)) return false;
    Rectangle box = entry && entry->thing ? entry->box : object_box(g,art,o,facing);
    float width = box.width*.96f, height = box.height*catalog[o.kind].anchor;
    Vector2 foot = {box.x+box.width*foot_across(o.kind,facing),box.y+height};
    if (o.kind == ROCK_HOME) {
        // The rock rises but its projected shadow stays on the sand.
        float rise = rock_lift(g)*zoom_scale(g->camera.zoom);
        foot.y += rise;
        height += rise;
    }
    *s = (CastShadow){.foot=foot,.width=width,.height=height,.kind=o.kind,.facing=facing};
    return true;
}

static void plan(Shadows *field, const Game *g, const Art *art, HomeView homes, bool draw)
{
    field->count = 0;
    Rectangle view = view_bounds();
    float z = zoom_scale(g->camera.zoom), night = night_amount(g->sky_ticks);
    // At dawn light comes from the right, at sunset from the left. Shorten
    // the cast around midday, when the sun is nearly above the neighborhood.
    float hour = fminf(1,g->sky_ticks/(float)DAYLIGHT_TICKS);
    float side = -cosf(PI*hour);
    Vector2 sun = {side,.62f};
    float magnitude = hypotf(sun.x,sun.y);
    sun = (Vector2){sun.x/magnitude,sun.y/magnitude};
    Source fixed[MAX_OBJECTS+1], *lights = fixed;
    size_t count = 0, total = g->town.count+homes.count;
    if (night > .08f) {
        if (total > MAX_OBJECTS) {
            lights = malloc((total+1)*sizeof *lights);
            if (!lights) lights = fixed;
        }
        for (size_t i = 0; i <= total; ++i) {
            bool ghost = i == total;
            Object o;
            int facing;
            if (ghost) {
                if (g->tool != PLACE || !(g->pinned || g->over_world) || preview_result(g) != PLACE_OK) break;
                o = g->preview;
                facing = g->preview_flipped;
            } else if (!caster(g,homes,i,&o,&facing)) continue;
            int idx = ghost ? g->moving : i < (size_t)g->town.count ? (int)i : -1;
            Vector2 foot;
            float range;
            float power = light_source(g,art,o,idx,facing,&foot,&range);
            if (power > 0) lights[count++] = (Source){foot,power*(ghost ? .65f : 1),range,i};
            if (lights == fixed && count == MAX_OBJECTS+1) break;
        }
    }
    for (size_t i = 0; i < total; ++i) {
        CastShadow s;
        if (!standing(g,art,homes,i,&s)) continue;
        const Vector2 foot = s.foot;
        const float width = s.width, reach = s.height+width;
        if (foot.x < view.x-reach || foot.x > view.x+view.width+reach ||
            foot.y < view.y-reach || foot.y > view.y+view.height+reach)
            continue;
        project_shadow(field,draw ? art : NULL,s,sun,.38f+.52f*fabsf(side),
                       (.13f+.09f*fabsf(side))*(1-night));
        // Take the two dominant sources, not a single average: lamps on
        // opposite sides should cast in opposite directions, never cancel.
        float best[2] = {0};
        Vector2 dirs[2] = {0};
        for (size_t j = 0; j < count; ++j) {
            Source light = lights[j];
            if (light.index == i) continue;
            float dx = foot.x-light.position.x, dy = 2*(foot.y-light.position.y);
            float reach2 = light.range+width*.38f;
            if (fabsf(dx) >= reach2 || fabsf(dy) >= reach2) continue;
            float d = hypotf(dx,dy);
            if (d < z || d >= reach2) continue;
            float u = fminf(1,(reach2-d)/light.range);
            float power = light.power*u*u*(3-2*u);
            if (power <= best[1]) continue;
            int n = power > best[0] ? 0 : 1;
            if (!n) { best[1] = best[0]; dirs[1] = dirs[0]; }
            best[n] = power;
            dirs[n] = (Vector2){dx/d,dy/d};
        }
        for (int j = 0; j < 2; ++j)
            project_shadow(field,draw ? art : NULL,s,dirs[j],.62f+.34f*best[j],.36f*best[j]);
    }
    if (lights != fixed) free(lights);
}

void plan_shadows(Shadows *field, const Game *g, const Art *art)
{
    HomeView homes = scene_homes(g,art);
    plan(field,g,art,homes,false);
    free_home_view(homes);
}

void draw_scene_shadows(Shadows *field, const Game *g, const Art *art, HomeView homes)
{
    plan(field,g,art,homes,true);
    draw_shadows(field,art);
}

void draw_shadows(const Shadows *field, const Art *art)
{
    for (int i = 0; i < field->count; ++i) draw_cast(field->casts[i],art);
}

// A raised object only crosses the lower part of a building's shadow.
// Feather the edges so a swimmer doesn't pop between lit and dark colors.
float shade_at(const Shadows *field, Vector2 foot, float elevation)
{
    if (!field) return 1; // Silhouette-only pass through the same drawing functions.
    float light = 1;
    for (int i = 0; i < field->count; ++i) {
        CastShadow s = field->casts[i];
        if (s.height <= elevation) continue;
        float x = foot.x-s.foot.x, y = 2*(foot.y-s.foot.y);
        float along = x*s.direction.x+y*s.direction.y;
        float across = fabsf(x*s.direction.y-y*s.direction.x);
        float length = s.length*(1-elevation/s.height);
        if (along < 0 || along >= length || across >= s.width*.5f) continue;
        float edge = fminf(1,(.5f-across/s.width)*6);
        float end = fminf(1,fminf(along,length-along)/(.18f*s.length));
        light *= 1-s.opacity*edge*end;
    }
    return fmaxf(.55f,light);
}
