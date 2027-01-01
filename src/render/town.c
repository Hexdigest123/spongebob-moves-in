/* Town object rendering and picking (HEX-29).
 * Called after the terrain renderer, inside the gameplay view transform. */
#include "game.h"
#include "core/prizes.h"
#include "render/boardwalk.h"
#include "render/haunts.h"
#include "render/homes.h"
#include "render/scenery.h"
#include "render/lighting.h"
#include "render/shadows.h"
#include "render/party.h"
#include "render/net.h"

#include <float.h>
#include <math.h>
#include <rlgl.h>
#include <stddef.h>

/* ---- layout ------------------------------------------------------------ */

typedef struct {
    Rectangle dst;  // Sprite rectangle in design units.
    Vector2 ground; // Footprint center on screen.
} Placement;

static bool kind_ok(int kind) { return kind >= 0 && kind < KIND_COUNT; }

static bool texture_ok(Texture2D t) { return t.id != 0 && t.width > 0 && t.height > 0; }

static Footprint preview_footprint(const Game *game)
{
    Object o = game->preview;
    if (game->mode == STORY && o.kind == BOATING_SCHOOL) {
        int side = campus_size(game,o,game->preview_flipped);
        return (Footprint){side,side};
    }
    return oriented(footprints[o.kind],game->preview_flipped);
}

static Placement place_object(const Game *game, const Art *art, Object obj, int flipped)
{
    const Footprint fp = oriented(footprints[obj.kind],flipped);
    const Texture2D tex = art->objects[obj.kind];
    int campus = game->mode == STORY && obj.kind == BOATING_SCHOOL ? campus_size(game,obj,flipped) : 0;
    const float width = (campus ? 148.f*campus/CAMPUS_SIZE : catalog[obj.kind].width) *
                        zoom_scale(game->camera.zoom);
    const float height = texture_ok(tex) ? width * (float)tex.height / (float)tex.width : width;
    Placement p;
    p.ground = campus ? school_base(game,obj,campus,flipped) :
               cell_screen(game->camera, obj.x + (fp.w - 1) * .5, obj.y + (fp.h - 1) * .5);
    // Both feet lie on tile corners. Neighbors can share a post along a
    // straight street or turn a corner by flipping the next length.
    if (obj.kind == FESTIVAL_PENNANTS)
        p.ground = cell_screen(game->camera,obj.x-((flipped & 1) ? .5 : 0),obj.y-((flipped & 1) ? 0 : .5));
    p.dst = (Rectangle){ p.ground.x - width * foot_across(obj.kind,flipped),
                         p.ground.y - catalog[obj.kind].anchor * height, width, height };
    if (obj.kind == ROCK_HOME)
        p.dst.y -= rock_lift(game)*zoom_scale(game->camera.zoom);
    // From behind, Jenkins' deck lies on the far side. His walls move half
    // a cell closer, or their contact shadow would show on bare sand.
    if (obj.kind == JENKINS_HOME && flipped >= 2) {
        p.dst.x += ((flipped & 1) ? 16 : -16)*zoom_scale(game->camera.zoom);
        p.dst.y += 8*zoom_scale(game->camera.zoom);
    }
    if (obj.kind == GLOVE_BALLOON) {
        float t = (float)(game->clock.ticks % (SIM_HZ*5)+game->clock.remainder)*2*PI/(SIM_HZ*5);
        float lift = width*.095f*(1+sinf(t));
        // Stretch the string with the swell while the knot stays anchored.
        p.dst.y -= lift;
        p.dst.height += lift;
    }
    return p;
}

static bool on_screen(Rectangle r, float margin)
{
    Rectangle view = view_bounds();
    return r.x + r.width >= view.x - margin && r.y + r.height >= view.y - margin &&
           r.x <= view.x + view.width + margin && r.y <= view.y + view.height + margin;
}

Rectangle object_box(const Game *game, const Art *art, Object object, int flipped)
{
    return place_object(game,art,object,flipped).dst;
}

static bool growing_tree(const Game *g, Object o)
{
    if (!orchard_kind(o.kind) || g->mode != STORY) return false;
    int slot = day_tree_at(&g->day,(Cell){o.x,o.y});
    return slot >= 0 && g->day.trees[slot].ticks > 0;
}

const Image *object_mask(const Game *g, const Art *art, Object object, int facing)
{
    int kind = object.kind;
    if (growing_tree(g,object)) return &art->growing_masks[kind-APPLE_TREE];
    if (kind == ROCK_HOME && rock_lift(g) > 0)
        return facing >= 2 ? &art->lifted_rear_mask : &art->lifted_rock_mask;
    return facing >= 2 ? &art->rear_masks[kind] : &art->masks[kind];
}

/* ---- stable depth order ------------------------------------------------ */

typedef struct { int64_t depth; int index; } DepthKey;

static bool key_before(DepthKey a, DepthKey b)
{
    return a.depth < b.depth || (a.depth == b.depth && a.index < b.index);
}

int64_t object_depth(const Town *town, int i)
{
    Object o = town->objects[i];
    Footprint fp = town_footprint(town,footprints,i);
    // Footprint center, in half cells. The school sprite is offset from it.
    return 2*((int64_t)o.x+o.y)+fp.w+fp.h-2;
}

static DepthKey depth_key(const Town *town, int i)
{
    return (DepthKey){object_depth(town,i),i};
}

/* Fills order with valid objects, back to front. Returns the count. */
static int depth_order(const Town *town, DepthKey order[MAX_OBJECTS])
{
    static DepthKey tmp[MAX_OBJECTS];
    int n = 0;
    const int count = town->count < MAX_OBJECTS ? town->count : MAX_OBJECTS;
    for (int i = 0; i < count; i++) {
        const Object o = town->objects[i];
        if (!kind_ok(o.kind)) continue;
        order[n++] = depth_key(town,i);
    }
    // Bottom-up merge sort: stable, O(n log n), no allocation.
    DepthKey *src = order, *dst = tmp;
    for (int width = 1; width < n; width *= 2) {
        for (int lo = 0; lo < n; lo += 2 * width) {
            int mid = lo + width < n ? lo + width : n;
            int hi = lo + 2 * width < n ? lo + 2 * width : n;
            int a = lo, b = mid, k = lo;
            while (a < mid && b < hi) dst[k++] = key_before(src[b], src[a]) ? src[b++] : src[a++];
            while (a < mid) dst[k++] = src[a++];
            while (b < hi) dst[k++] = src[b++];
        }
        DepthKey *swap = src; src = dst; dst = swap;
    }
    if (src != order)
        for (int i = 0; i < n; i++) order[i] = src[i];
    return n;
}

/* ---- primitives -------------------------------------------------------- */

static Color fade(Color c, float alpha)
{
    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;
    c.a = (unsigned char)((float)c.a * alpha);
    return c;
}

static void fill_tri(Vector2 a, Vector2 b, Vector2 c, Color color)
{
    // raylib wants counter-clockwise order on screen (y down): negative cross product.
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0.0f) DrawTriangle(a, c, b, color);
    else DrawTriangle(a, b, c, color);
}

/* Screen corners of the cell rectangle [x, x+w) x [y, y+h). */
static void diamond(TownCamera cam, int x, int y, int w, int h, Vector2 q[4])
{
    double left = x-.5, top = y-.5;
    q[0] = cell_screen(cam,left,top);
    q[1] = cell_screen(cam,left+w,top);
    q[2] = cell_screen(cam,left+w,top+h);
    q[3] = cell_screen(cam,left,top+h);
}

static void draw_diamond(const Vector2 q[4], Color fill, Color line, float thick)
{
    if (fill.a) {
        fill_tri(q[0], q[1], q[2], fill);
        fill_tri(q[0], q[2], q[3], fill);
    }
    if (line.a)
        for (int i = 0; i < 4; i++) DrawLineEx(q[i], q[(i + 1) % 4], thick, line);
}

/* ---- silhouette shader for outlines ------------------------------------ */

static const char *const OUTLINE_FS_330 =
    "#version 330\n"
    "in vec2 fragTexCoord; in vec4 fragColor;\n"
    "uniform sampler2D texture0; out vec4 finalColor;\n"
    "void main(){ finalColor = vec4(fragColor.rgb, fragColor.a * texture(texture0, fragTexCoord).a); }\n";
static const char *const OUTLINE_FS_120 =
    "#version 120\n"
    "varying vec2 fragTexCoord; varying vec4 fragColor; uniform sampler2D texture0;\n"
    "void main(){ gl_FragColor = vec4(fragColor.rgb, fragColor.a * texture2D(texture0, fragTexCoord).a); }\n";
static const char *const OUTLINE_FS_100 =
    "#version 100\nprecision mediump float;\n"
    "varying vec2 fragTexCoord; varying vec4 fragColor; uniform sampler2D texture0;\n"
    "void main(){ gl_FragColor = vec4(fragColor.rgb, fragColor.a * texture2D(texture0, fragTexCoord).a); }\n";

static Shader outline;
static bool tried;

void unload_outline(void)
{
    if (IsShaderValid(outline)) UnloadShader(outline);
    outline = (Shader){0};
    tried = false;
}

static const Shader *silhouette_shader(void)
{
    if (!tried) {
        tried = true;
        const char *fs = NULL;
        switch (rlGetVersion()) {
        case RL_OPENGL_33: case RL_OPENGL_43: fs = OUTLINE_FS_330; break;
        case RL_OPENGL_21: fs = OUTLINE_FS_120; break;
        case RL_OPENGL_ES_20: case RL_OPENGL_ES_30: fs = OUTLINE_FS_100; break;
        default: break;
        }
        if (fs) outline = LoadShaderFromMemory(NULL, fs);
    }
    return IsShaderValid(outline) ? &outline : NULL;
}

static void draw_sprite(Texture2D tex, Rectangle dst, Color tint)
{
    DrawTexturePro(tex, (Rectangle){ 0, 0, (float)tex.width, (float)tex.height }, dst,
                   (Vector2){ 0, 0 }, 0.0f, tint);
}

static void draw_facing(Texture2D texture, bool flipped, Rectangle dst, Color tint)
{
    Rectangle src = {0,0,flipped ? -texture.width : texture.width,texture.height};
    DrawTexturePro(texture,src,dst,(Vector2){0},0,tint);
}

// Mirrored artwork whose signs and clocks still read correctly, if it exists.
static Texture2D reversed(const Art *art, int kind, int facing)
{
    if (facing == 3 && kind == CLOCK_TOWER) return art->tower_rear_reverse;
    return facing == 1 ? art->reverse[kind] : (Texture2D){0};
}

static const Color HL_GOLD = { 255, 206, 84, 255 };
static const Color HL_AQUA = { 92, 236, 228, 255 };
static const Color HL_VALID = { 96, 232, 132, 255 };
static const Color HL_INVALID = { 255, 92, 92, 255 };

static Rectangle barricade(Placement p, float zoom, ShopBadge badge)
{
    float s = fminf(1.35f, .72f+zoom*.28f);
    float base = p.ground.y+p.dst.width*.18f;
    // At low zoom the timer would grow over the plate on these shorter roofs.
    if (badge.kind == JUICE_BAR || badge.kind == ICE_CREAM || badge.kind == FLOWER_SHOP)
        s = fminf(s,(base-badge.center.y-20*badge.scale)/58);
    if (badge.kind == PERFUME_SHOP) {
        // Stand at the front of the 2x2 lot, below the gold shop pendant.
        base = p.ground.y+32*zoom;
        s = fminf(s,(base-p.dst.y-.79f*p.dst.height)/58);
    }
    return (Rectangle){p.ground.x-54*s,base-58*s,108*s,58*s};
}

void draw_site_timer(const Game *g, const Art *art, Rectangle sign, int ticks, int target, bool queued, float opacity)
{
    bool builder = target > 0 && g->day.builder == target;
    int sec = (site_eta(g,ticks,target)+SIM_HZ-1)/SIM_HZ;
    const char *time = queued ? "Queued" : TextFormat("%d:%02d",sec/60,sec%60);
    Font font = art->title;
    Vector2 size = MeasureTextEx(font,time,25,.5f);
    float s = sign.width/108;
    rlPushMatrix();
    rlTranslatef(sign.x,sign.y,0);
    rlScalef(s,s,1);
    DrawTextEx(font,time,(Vector2){54-size.x/2,29-size.y/2},25,.5f,Fade(builder ? HL_VALID : WHITE,opacity));
    rlPopMatrix();
}

// Keep the full blueprint faintly visible and assemble the painted building
// from its base upward. The striped sawhorse faces the player on both sides.
static void paint_site(const Game *g, const Art *art, Placement p, int k, int facing, int ticks, int total,
                       bool hovered, int target, bool queued, Rectangle sign)
{
    bool flip = facing & 1;
    Texture2D tex = facing >= 2 ? art->rear[k] : art->objects[k];
    if (reversed(art,k,facing).id) {
        tex = reversed(art,k,facing);
        flip = false;
    }
    float remaining = ticks/(float)total;
    draw_facing(tex,flip,p.dst,(Color){152,232,255,86});
    Rectangle built = p.dst;
    built.y += remaining*built.height;
    built.height *= 1-remaining;
    Rectangle src = {0,remaining*tex.height,flip ? -tex.width : tex.width,(1-remaining)*tex.height};
    DrawTexturePro(tex,src,built,(Vector2){0},0,WHITE);

    float s = sign.width/108;
    Color ink = {47,34,41,255}, wood = {179,102,47,255}, paint = {255,135,31,255};
    Color trim = hovered ? HL_AQUA : (Color){255,220,128,255};
    rlPushMatrix();
    rlTranslatef(sign.x,sign.y,0);
    rlScalef(s,s,1);
    DrawEllipse(54,56,53,6,(Color){43,26,38,78});
    for (int i = -1; i <= 1; i+=2) {
        Vector2 a = {54+i*32,15}, b = {54+i*39,57};
        DrawLineEx(a,b,13,ink);
        DrawLineEx(a,b,8,wood);
    }
    DrawRectangleRounded((Rectangle){0,0,108,48},.22f,8,ink);
    DrawRectangleRounded((Rectangle){3,3,102,42},.15f,8,trim);
    DrawRectangle(5,5,98,10,paint);
    for (int i = 0; i < 5; ++i)
        DrawLineEx((Vector2){11+19*i,13},(Vector2){19+19*i,7},6,WHITE);
    DrawRectangleRounded((Rectangle){5,16,98,27},.18f,8,(Color){13,52,76,255});
    for (int x = 11; x <= 97; x+=86) DrawCircle(x,29,2.4f,trim);
    rlPopMatrix();
    draw_site_timer(g,art,sign,ticks,target,queued,1);
}

static void draw_site(const Game *g, const Art *art, Placement p, int index, int lot, float zoom)
{
    paint_site(g,art,p,lot_kinds[lot],g->town.flipped[index],g->day.construction[lot],
               build_ticks(lot),index == g->hovered,lot+1,
               city_work_queued(NULL,&g->day,&g->day.construction[lot]),barricade(p,zoom,(ShopBadge){0}));
}

static bool grill_cooking(const Game *game, int kind)
{
    if (kind != KRUSTY_KRAB || game->mode != STORY) return false;
    if (game->day.work[NEPTUNE].phase == WORK_INSIDE &&
        game->day.work[SPONGEBOB].phase == WORK_INSIDE) return true;
    int slots = day_slots(&game->day,GRILL);
    for (int i = 0; i < slots; ++i) {
        Job job = game->day.kitchen.jobs[job_slot(GRILL,i)];
        if (job.food >= 0 && job.ticks > 0) return true;
    }
    return false;
}

static bool branch_cooking(const CityBranch *b)
{
    if (!b || b->station != GRILL || b->construction) return false;
    for (int i = 0; i < b->slots && i < BRANCH_JOB_COUNT; ++i)
        if (b->jobs[i].food >= 0 && b->jobs[i].ticks > 0) return true;
    return false;
}

static void draw_object(const Game *game, const Art *art, Texture2D texture, int kind,
                        int facing, Rectangle dst, Color tint, bool cooking)
{
    if (kind == GARDEN && game->mode == STORY && !day_built(&game->day,PINEAPPLE_LOT) &&
        texture_ok(art->garden_closed)) {
        float bottom = dst.y + dst.height;
        dst.height = dst.width * art->garden_closed.height / art->garden_closed.width;
        dst.y = bottom - dst.height;
        draw_sprite(art->garden_closed,dst,tint);
        return;
    }
    if (facing >= 2) {
        const Texture2D sign = reversed(art,kind,facing);
        draw_facing(sign.id ? sign : texture,(facing & 1) && !sign.id,dst,tint);
        if (cooking) {
            // The side window survives on the rear elevation. Keep the
            // supplied moving customers there, without the front entrance.
            Texture2D active = art->grill[game->clock.ticks / (SIM_HZ/3) % 4][0];
            if (texture_ok(active)) {
                Rectangle src = {188,283,117,185};
                float x = (facing & 1) ? 682-src.x-src.width : src.x;
                Rectangle window = {dst.x+x*dst.width/682,dst.y+src.y*dst.height/546,
                                    src.width*dst.width/682,src.height*dst.height/546};
                if (facing & 1) src.width = -src.width;
                DrawTexturePro(active,src,window,(Vector2){0},0,tint);
            }
        }
        return;
    }
    if (cooking) {
        int frame = game->clock.ticks / (SIM_HZ/3) % 4;
        Texture2D active = art->grill[frame][facing];
        if (texture_ok(active)) {
            draw_sprite(active,dst,tint);
            return;
        }
    }
    if (facing && art->reverse[kind].id) {
        draw_sprite(art->reverse[kind],dst,tint);
        return;
    }
    draw_facing(texture,facing,dst,tint);
}

// Both columns are lettered forward. Match the roof without flipping the glyphs.
void draw_marquee(const Art *art, Rectangle box, int facing, bool opening, Color tint)
{
    if (!art->marquee.id) return;
    Rectangle src = {(facing & 1)*682,0,682,546};
    DrawTexturePro(art->marquee,src,box,(Vector2){0},0,tint);
    if (opening) {
        src.y = 546;
        DrawTexturePro(art->marquee,src,box,(Vector2){0},0,tint);
    }
}

static int branch_number(const Game *g, const CityBranch *branch)
{
    if (branch) return branch->number;
    return g->branch_number ? g->branch_number : 2;
}

ShopBadge shop_badge(const Game *g, int kind, Rectangle box, int facing,
                     const CityBranch *branch, bool preview)
{
    if (g->mode != STORY || civilian_house_kind(kind)) return (ShopBadge){0};
    int number = 0;
    if (branch || (preview && g->branch_preview && chain_kind(g->branch_station) == kind))
        number = branch_number(g,branch);
    else if (kind != KRUSTY_KRAB) {
        // A paid site already distinguishes the original, even before opening.
        for (size_t i = 0, n = city_branch_count(g->city); i < n; ++i) {
            if (chain_kind(city_branch(g->city,i)->station) == kind) {
                number = 1;
                break;
            }
        }
    }
    if (!number) return (ShopBadge){0};
    ShopBadge badge = shop_plate(kind,number,box,facing,zoom_scale(g->camera.zoom));
    if (badge.number) badge.branch = branch;
    return badge;
}

// Reserve the same upright numbers for both production pickups and rent.
Rectangle shop_number_box(const Game *g, int kind, Rectangle box, int facing,
                          const CityBranch *b, float *plate_width)
{
    if (plate_width) *plate_width = 0;
    if (grill_marquee(b)) {
        if (b->construction) return (Rectangle){0};
        // Opaque bounds in the two forward-reading 682x546 marquee frames.
        float sx = box.width/682, sy = box.height/546;
        return (Rectangle){box.x+(facing & 1 ? 127 : 413)*sx,box.y+12*sy,142*sx,176*sy};
    }
    ShopBadge badge = shop_badge(g,kind,box,facing,b,false);
    if (!badge.number) return (Rectangle){0};
    if (plate_width) *plate_width = badge.scale*shop_plate_limit(badge);
    float w = badge.scale*badge.max_width, h = badge.scale*(kind == KELPSHAKE ? 40 : 34);
    return (Rectangle){badge.center.x-w/2,badge.center.y-h/2,w,h};
}

ShopBadge shop_plate(int kind, int number, Rectangle box, int facing, float scale)
{
    // Keep the original grill unmarked and the second grill's existing marquee.
    if (!number || (kind == KRUSTY_KRAB && number <= 2)) return (ShopBadge){0};

    // Stay on opaque artwork in both elevations so the existing pick and
    // shadow masks include the whole plate. Mirror the mount, never the type.
    Vector2 mount = {.5f,.36f};
    float max_width = 54;
    if (kind == KRUSTY_KRAB) {
        // On the far roof arch, clear of the smokestack, flags and side window.
        mount = (Vector2){.72f,.315f};
        max_width = 42;
    }
    if (kind == BAKERY) mount = (Vector2){.525f,.36f}; // Front bread roll.
    if (kind == MARKET) mount = (Vector2){.355f,.48f};  // Left signpost.
    if (kind == JUICE_BAR) mount = (Vector2){.61f,.43f}; // Thatch below the barbell.
    if (kind == FLOWER_SHOP) {
        // The tiles below the right signpost clear the rear entrance arrow.
        mount = (Vector2){.58f,.45f};
        scale *= .8f;
    }
    if (kind == PERFUME_SHOP) {
        // Low on the neck, clear of the pendant and both rows of pickups.
        // Keep a full-height digit even though the plate can't widen as far.
        mount = (Vector2){.47f,.572f};
        scale *= .78f;
        max_width = 40;
    }
    if (kind == ICE_CREAM) {
        // The narrow roof panel clears ICE. On the back, use the blank sign
        // instead so the entrance chevron stays clear at minimum zoom.
        mount = facing & 2 ? (Vector2){.64f,.34f} : (Vector2){.24f,.42f};
        scale *= .75f;
    }
    if (kind == KELPSHAKE) mount = (Vector2){facing & 2 ? .54f : .485f,.408f};
    Vector2 center = {box.x+box.width*(facing & 1 ? 1-mount.x : mount.x),box.y+box.height*mount.y};
    return (ShopBadge){center,scale,max_width,kind,number,NULL};
}

// A numbered porthole sits above the bottle label. Light one brass stud
// per busy blender; both lights read only this address's queue.
static void shake_porthole(const Game *g, ShopBadge badge, float r, Color tint, bool lights_only)
{
    Vector2 center = badge.center;
    const Color ink = ColorTint((Color){41,48,13,255},tint);
    const Color gold = ColorTint((Color){255,231,96,255},tint);
    if (!lights_only) {
        DrawCircleV((Vector2){center.x,center.y+.09f*r},r*1.03f,ink);
        DrawCircleV(center,r,ink);
        DrawCircleV(center,r*.92f,gold);
        DrawCircleV(center,r*.79f,ColorTint((Color){121,26,23,255},tint));
        DrawCircleV(center,r*.70f,ColorTint((Color){185,42,30,255},tint));
    }
    for (int i = 0; i < SHAKE_COUNT; ++i) {
        Job j = badge.branch ? badge.branch->jobs[i] :
                badge.number == 1 ? g->day.kitchen.jobs[job_slot(SHAKE_BAR,i)] : (Job){-1,0};
        bool busy = j.food == KELP_SHAKE && j.ticks;
        Vector2 light = {center.x+(2*i-1)*r*.92f,center.y};
        if (lights_only && !busy) continue;
        if (!lights_only) DrawCircleV(light,r*.239f,ink);
        DrawCircleV(light,r*.159f,busy ? ColorTint((Color){153,255,90,255},tint) :
                                       ColorTint((Color){160,136,59,255},tint));
        DrawCircleV((Vector2){light.x-r*.044f,light.y-r*.055f},.057f*r,busy ? tint : gold);
    }
}

// Two brass screws hold the enamel face. Widen it for longer addresses
// before reducing the type size; the mount stays fixed on a turn.
static void address_plate(Vector2 center, float z, float width, Color enamel, Color tint)
{
    Color ink = ColorTint((Color){49,27,24,255},tint);
    Color brass = ColorTint((Color){203,115,31,255},tint);
    Color gold = ColorTint((Color){255,223,93,255},tint);
    float half = width*.5f;
    rlPushMatrix();
    rlTranslatef(center.x,center.y,0);
    rlScalef(z,z,1);
    DrawRectangleRounded((Rectangle){-half,-15,width,32},.65f,8,ink);
    DrawRectangleRounded((Rectangle){2-half,-13,width-4,28},.60f,8,brass);
    DrawRectangleRounded((Rectangle){2-half,-13,width-4,25},.66f,8,gold);
    DrawRectangleRounded((Rectangle){4-half,-11,width-8,21},.62f,8,ColorTint(enamel,tint));
    for (int side = -1; side <= 1; side += 2) {
        float x = side*(half-4);
        DrawCircleV((Vector2){x,0},2.4f,ink);
        DrawCircleV((Vector2){x,-.4f},1.6f,gold);
    }
    rlPopMatrix();
}

void draw_shop_badge(const Game *g, const Art *art, ShopBadge badge, Color tint, bool lights_only)
{
    if (!badge.number || !art->title.texture.id) return;
    float z = badge.scale;
    const char *text = TextFormat("%d",badge.number);
    float r = catalog[KELPSHAKE].width*z*.131f;
    bool shake = badge.kind == KELPSHAKE;
    float width = shop_plate_limit(badge);
    float size = shake ? 1.55f*r : 25*z, span = shake ? 1.20f*r : (width-20)*z;
    Vector2 m = MeasureTextEx(art->title,text,size,0);
    if (shake) shake_porthole(g,badge,r,tint,lights_only);
    else if (!lights_only) {
        Color face = badge.kind == BAKERY ? (Color){159,36,23,255} : (Color){22,48,83,255};
        if (badge.kind == JUICE_BAR) face = (Color){9,82,72,255};
        if (badge.kind == ICE_CREAM) face = (Color){136,26,81,255};
        if (badge.kind == FLOWER_SHOP) face = (Color){37,81,32,255};
        if (badge.kind == PERFUME_SHOP) face = (Color){96,25,98,255};
        address_plate(badge.center,z,fminf(width,fmaxf(SINGLE_PLATE_WIDTH,m.x/z+20)),face,tint);
    }
    if (m.x > span) {
        size *= span/m.x;
        m = MeasureTextEx(art->title,text,size,0);
    }
    Vector2 p = {badge.center.x-m.x*.5f,badge.center.y-m.y*.51f};
    DrawTextEx(art->title,text,p,size,0,ColorTint((Color){255,252,205,255},tint));
}

static void outline_layers(Texture2D tex, Rectangle dst, Color color, float scale, bool mirror)
{
    Rectangle src = {0,0,mirror ? -tex.width : tex.width,tex.height};
    static const float dirs[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 },
                                      { 0.7071f, 0.7071f }, { -0.7071f, 0.7071f },
                                      { 0.7071f, -0.7071f }, { -0.7071f, -0.7071f } };
    const float s = scale < 0.6f ? 0.6f : scale;
    const float rings[3] = { 7.0f * s, 4.5f * s, 2.5f * s };
    const float alpha[3] = { 0.12f, 0.22f, 1.0f };
    for (int r = 0; r < 3; r++)
        for (int d = 0; d < 8; d++) {
            Rectangle o = dst;
            o.x += dirs[d][0] * rings[r];
            o.y += dirs[d][1] * rings[r];
            DrawTexturePro(tex,src,o,(Vector2){0},0,fade(color,alpha[r]));
        }
}

/* Soft glow plus crisp outline around the sprite silhouette; drawn under the sprite. */
static void draw_outline(Texture2D tex, Rectangle dst, Color color, float scale, bool mirror)
{
    const Shader *shader = silhouette_shader();
    if (!shader) {
        BeginBlendMode(BLEND_ADDITIVE);
        draw_facing(tex,mirror,dst,fade(color,.35f));
        EndBlendMode();
        return;
    }
    BeginShaderMode(*shader);
    outline_layers(tex,dst,color,scale,mirror);
    EndShaderMode();
}

void draw_cake_targets(const Game *g, const Art *art)
{
    const CakeArea *area = &g->cake.area;
    Cell start = {area->center.x-CAKE_RADIUS,area->center.y-CAKE_RADIUS};
    float z = zoom_scale(g->camera.zoom);
    Vector2 rim[4];
    diamond(g->camera,start.x,start.y,CAKE_SIDE,CAKE_SIDE,rim);
    draw_diamond(rim,BLANK,(Color){43,30,39,230},9);
    draw_diamond(rim,BLANK,HL_GOLD,5);
    for (int y = 0; y < CAKE_SIDE; ++y)
        for (int x = 0; x < CAKE_SIDE; ++x) {
            Vector2 tile[4];
            diamond(g->camera,start.x+x,start.y+y,1,1,tile);
            bool marked = area->parts[y][x] != 0;
            draw_diamond(tile,marked ? fade(HL_GOLD,.4f) : BLANK,
                         marked ? HL_GOLD : fade(WHITE,.28f),marked ? 3 : 1);
        }
    // Repaint just the affected silhouettes over the dimmed street. Even a
    // second plant on the same tile is visible in the preview.
    for (int y = 0; y < CAKE_SIDE; ++y)
        for (int x = 0; x < CAKE_SIDE; ++x)
            for (int part = 0; part < 2; ++part) {
                Cell root = {start.x+x,start.y+y};
                SceneryHit hit;
                if (!(area->parts[y][x] & (1<<part)) || !scenery_piece(g,art,root,part,&hit)) continue;
                Texture2D tex = art->objects[hit.kind];
                draw_outline(tex,hit.box,HL_GOLD,z,hit.mirror);
                draw_facing(tex,hit.mirror,hit.box,WHITE);
            }
}

/* Layered soft contact shadow under the footprint center. */
static void draw_shadow(Vector2 ground, float width, float fraction, float strength)
{
    if (fraction <= 0.0f) return;
    const float r = fraction * width;
    const Color base = { 8, 26, 44, 255 };
    for (int i = 0; i < 4; i++) {
        float k = 1.0f - 0.2f * (float)i;
        DrawEllipseV((Vector2){ ground.x, ground.y + r * 0.04f }, r * k, r * k * 0.46f,
                     fade(base, (0.07f + 0.03f * (float)i) * strength));
    }
}

/* ---- passes ------------------------------------------------------------ */

static void draw_grid(const Game *game)
{
    const TownCamera cam = game->camera;
    const Color line = { 67, 87, 100, game->grid ? 90 : 62 };
    const float t = 1.25f;
    Cell cell;
    if (!landscape_center(cam,&cell)) return;
    Cell center = city_parcel(cell);
    int reach = 2+(int)ceilf((view_bounds().width/128+view_bounds().height/64)/
                             (DAY_EDGE*zoom_scale(cam.zoom)));
    for (int py = center.y-reach; py <= center.y+reach; ++py) {
      for (int px = center.x-reach; px <= center.x+reach; ++px) {
        Cell p = {px*DAY_EDGE,py*DAY_EDGE};
        if (!town_land(game,p)) continue;
        double x = p.x - .5, y = p.y - .5;
        for (int i = 0; i <= DAY_EDGE; i++) {
            if (i || !town_land(game, (Cell){p.x, p.y-1}))
                DrawLineEx(cell_screen(cam, x, y+i), cell_screen(cam, x+DAY_EDGE, y+i), t, line);
            if (i || !town_land(game, (Cell){p.x-1, p.y}))
                DrawLineEx(cell_screen(cam, x+i, y), cell_screen(cam, x+i, y+DAY_EDGE), t, line);
        }
      }
    }
}

static void draw_road_hover(const Game *game)
{
    const Cell c = game->hover_cell;
    if (!game->over_world || (!town_inside(c) && !game->city)) return;
    const bool blocked = !town_land(game,c) || town_at(&game->town,footprints,c) >= 0 ||
        (!town_inside(c) && city_obstacle(game->city,c)) || city_ground(game->city,c) == GROUND_PLANKS ||
        (game->mode == STORY && game->city && city_at(game->city,c)) ||
        (game->mode == STORY && (day_clearing(&game->day,c,0) >= 0 || day_clearing(&game->day,c,1) >= 0));
    const Color tint = blocked ? HL_INVALID : game->erasing ? (Color){ 255, 168, 120, 255 } : HL_AQUA;
    Vector2 q[4];
    diamond(game->camera, c.x, c.y, 1, 1, q);
    draw_diamond(q, fade(tint, 0.22f), fade(tint, 0.85f), 2.0f);
}

static void draw_bubbles(const Game *game, const Art *art)
{
    enum { BUBBLES = 9 };
    const Texture2D tex = art->ui[UI_BUBBLE];
    Color tint = bubble_tint(game->sky_ticks);
    const float t = (float)((double)game->clock.ticks + game->clock.remainder) / (float)SIM_HZ;
    const Rectangle view = view_bounds();
    const float span = view.height + 80.0f;
    for (int i = 0; i < BUBBLES; i++) {
        // Deterministic per-bubble parameters from a small integer hash.
        unsigned h = (unsigned)i * 2654435761u;
        float u1 = (float)((h >> 8) & 1023u) / 1023.0f;
        float u2 = (float)((h >> 18) & 1023u) / 1023.0f;
        float u3 = (float)(((h * 40503u) >> 12) & 1023u) / 1023.0f;
        float speed = 14.0f + 16.0f * u2;   // Design units per second: slow.
        float size = 7.0f + 9.0f * u3;
        float rise = fmodf(t * speed + u1 * span, span);
        float y = view.y + view.height + 40.0f - rise;
        float x = view.x + 60.0f + u1 * (view.width - 120.0f) +
                  sinf(t * (0.5f + u2 * 0.4f) + (float)i) * 10.0f;
        float edge = fminf(rise / 140.0f, (span - rise) / 140.0f);
        float alpha = 0.42f * fminf(1.0f, fmaxf(0.0f, edge));
        if (alpha <= 0.0f) continue;
        Rectangle dst = { x - size / 2.0f, y - size / 2.0f, size, size };
        if (texture_ok(tex)) {
            dst.height = size * (float)tex.height / (float)tex.width;
            draw_sprite(tex, dst, fade(tint, alpha));
        } else {
            Vector2 c = { x, y };
            DrawCircleLinesV(c, size / 2.0f, fade(ColorTint((Color){210,245,255,255},tint),alpha));
            DrawCircleV((Vector2){ x - size * 0.18f, y - size * 0.18f }, size * 0.12f,
                        fade(tint, alpha));
        }
    }
}

static void draw_placement(const Game *game, const Art *art)
{
    const Object g = game->preview;
    if (!kind_ok(g.kind) || !(game->pinned || game->over_world)) return;
    Footprint fp = preview_footprint(game);
    const bool ok = preview_result(game) == PLACE_OK;
    const Color tint = ok ? HL_VALID : HL_INVALID;
    const TownCamera cam = game->camera;

    // Footprint: soft overall fill, per-cell inner lines, bright border.
    Vector2 q[4];
    diamond(cam, g.x, g.y, fp.w, fp.h, q);
    draw_diamond(q, fade(tint, 0.26f), (Color){ 0 }, 0.0f);
    for (int dy = 0; dy < fp.h; dy++)
        for (int dx = 0; dx < fp.w; dx++) {
            Vector2 c[4];
            diamond(cam, g.x + dx, g.y + dy, 1, 1, c);
            draw_diamond(c, (Color){ 0 }, fade(tint, 0.35f), 1.0f);
        }
    draw_diamond(q, (Color){ 0 }, fade(tint, 0.95f), 2.5f);

    // Ghost sprite.
    bool growing = orchard_kind(g.kind) &&
                   (game->moving < 0 || growing_tree(game,game->town.objects[game->moving]));
    const Texture2D tex = growing ? art->growing[g.kind-APPLE_TREE] :
                          game->preview_flipped >= 2 ? art->rear[g.kind] : art->objects[g.kind];
    if (!texture_ok(tex)) return;
    const Placement p = place_object(game,art,g,game->preview_flipped);
    draw_shadow(p.ground, p.dst.width, catalog[g.kind].shadow, 0.6f);
    Color ghost = ok ? (Color){ 235, 255, 240, 218 } : (Color){ 255, 170, 170, 170 };
    bool extra = game->mode == STORY && game->branch_preview;
    const CityBranch *branch = extra ? city_location(game->city,game->branch_moving) : NULL;
    bool cooking = extra ? branch_cooking(branch) : grill_cooking(game,g.kind);
    draw_object(game,art,tex,g.kind,game->preview_flipped,p.dst,ColorTint(ghost,bubble_tint(game->sky_ticks)),cooking);
    if (ok) preview_light(game,art,p.dst);
    if (extra && g.kind == KRUSTY_KRAB && branch_number(game,branch) == 2)
        draw_marquee(art,p.dst,game->preview_flipped,branch && branch->opening,ghost);
    ShopBadge badge = shop_badge(game,g.kind,p.dst,game->preview_flipped,branch,true);
    // Keep the address legible even through the red invalid-placement wash.
    draw_shop_badge(game,art,badge,g.kind == KELPSHAKE ? ghost : ColorLerp(ghost,WHITE,.6f),false);
    if (catalog_rotatable(g.kind)) {
        // Mark the entrance edge even when the door faces away from the camera.
        int side = (door_facing(g.kind,game->preview_flipped) + 1) % 4;
        Vector2 a = q[side], b = q[(side+1)%4];
        Vector2 dir = {side < 2 ? 1 : -1, (side == 1 || side == 2) ? .5f : -.5f};
        Vector2 mid = {(a.x+b.x)*.5f,(a.y+b.y)*.5f};
        for (int pass = 0; pass < 2; ++pass) {
            Color c = pass ? (Color){255,221,77,255} : (Color){57,38,27,255};
            float w = pass ? 5 : 9;
            Vector2 tip = {mid.x+dir.x*28,mid.y+dir.y*28};
            Vector2 base = {mid.x+dir.x*13,mid.y+dir.y*13};
            for (int s = -1; s <= 1; s+=2) {
                Vector2 end = {base.x-dir.y*28*s,base.y+dir.x*7*s};
                DrawLineEx(tip,end,w,c);
                DrawCircleV(end,w/2,c);
            }
            DrawCircleV(tip,w/2,c);
        }
    }
}

// Full-figure dialogue art has been stretched to power-of-two textures in
// the export. Restore the figure proportions before anchoring the feet.
static const Vector2 figure_size[RESIDENT_COUNT] = {
    [KRABS]={54,70}, [SPONGEBOB]={54,68}, [DAVE]={37,75},
    [PATRICK]={65,78}, [SQUIDWARD]={39,90},
    [SANDY]={76,78}, [JUDY]={37,75}, [HARRY]={39,78}, [PLANKTON]={36,52}, [LARRY]={92,96},
    [PUFF]={78,78}, [BOT_RED]={54,62}, [BOT_GREEN]={54,62}, [BOT_BLUE]={54,62},
    [OFFICER_TALL]={40,88}, [OFFICER_SHORT]={46,74}, [NEPTUNE]={80,98}, [PEARL]={93,93},
    [GENE]={42,80}, [MAN_RAY]={82,94}, [FRANK]={39,78}, [MARTHA]={37,75}, [TOMMY]={37,75},
    [BILL]={32,87}, [SQUILLIAM]={39,90}
};

static float ease(float start, float end, float frame)
{
    float t = fmaxf(0,fminf(1,(frame-start)/(end-start)));
    return t*t*(3-2*t);
}

static float snag_lift(float f)
{
    return ease(NET_CONTACT,NET_CONTACT+12,f)*(1-ease(NET_RELEASE,NET_RELEASE+10,f))*
           (17+3*sinf((f-NET_CONTACT)*.46f));
}

Rectangle resident_box(const Game *g, int who)
{
    float z = zoom_scale(g->camera.zoom);
    Vector2 pos = g->walkers[who].position;
    float lag = 1-(float)g->clock.remainder;
    pos.x -= g->gait[who].step.x*lag;
    pos.y -= g->gait[who].step.y*lag;
    if (encounter_annoyed(g,who) && g->encounters.at_home) {
        Cell c = g->day.lots[SQUIDWARD_LOT];
        int facing = day_lot_facing(&g->day,SQUIDWARD_LOT);
        float side = facing & 2 ? -1 : 1;
        pos = (Vector2){c.x+.5f+side*(facing & 1 ? .6f : 1.6f),
                        c.y+.5f+side*(facing & 1 ? 1.6f : .6f)};
    }
    Vector2 base = cell_screen(g->camera, pos.x, pos.y);
    float step = lagoon_gate(g,who)/SIGN_STEP;
    if (step > 0) {
        // Round the nearer post, then pass behind the board. The actual
        // walkable cell remains the landing reserved by the street planner.
        Cell c = g->day.lots[LAGOON_LOT];
        Vector2 sign = cell_screen(g->camera,c.x,c.y);
        float dx = base.x-sign.x, dy = base.y-sign.y;
        if (dy > 0) base.x += copysignf(25*z,dx)*sinf(step*PI);
        base.x -= dx*(1-step);
        base.y -= (dy+12*z)*(1-step);
    }
    if (who == PATRICK && g->day.work[who].phase == WORK_OUTSIDE) base.y += 14*z;
    float width = figure_size[who].x * z, height = figure_size[who].y * z;
    if (encounter_napping(g,who)) {
        width = figure_size[who].y*z;
        height = figure_size[who].x*z*.84f;
    }
    Rectangle body = {base.x - width/2, base.y - height, width, height};
    if (bubble_rider(g,who)) return bubble_lift(g,who,body);
    if (who == SQUIDWARD && net_mishap(g)) body.y -= z*snag_lift(mishap_frame(g));
    return body;
}

// Swing the handle around the hand, with staggered strokes for the two friends.
static void fishing_net(const Game *g, const Art *art, int who, Rectangle body)
{
    int id = day_trip(&g->day,who);
    if (id < 0 || !g->day.trips[id].ticks || g->day.trips[id].fields) return;
    float z = zoom_scale(g->camera.zoom);
    Vector2 target = fishing_target(g,id);
    Vector2 pos = g->walkers[who].position;
    bool left = encounter_left(g,who);
    float phase = g->walkers[who].breath*1.65f + (who == PATRICK ? PI : 0);
    float reach = fmaxf(0,sinf(phase));
    float swing = hypotf(target.x-pos.x,target.y-pos.y) < 3 ? 53 : 14;
    float tilt = (31 + swing*reach*reach - 10*cosf(phase))*DEG2RAD;
    Vector2 hand = actor_anchor(art,who,body,left);
    Vector2 rim = {hand.x+(left ? -66 : 66)*z*sinf(tilt),hand.y-66*z*cosf(tilt)};
    JellyNet net = {hand,rim,z,.72f+.24f*sinf(phase*2),who};
    net_back(net);
    net_front(net);
}

static void fishing_targets(const Game *g, const Shadows *shadows)
{
    if (g->mode != STORY) return;
    for (int id = 0; id < TRIP_COUNT; ++id) {
        FishingTrip t = g->day.trips[id];
        if (t.ticks <= 0 || t.fields) continue;
        Vector2 world = fishing_target(g,id);
        Vector2 p = cell_screen(g->camera,world.x,world.y);
        float z = zoom_scale(g->camera.zoom);
        float phase = (float)(g->clock.ticks % (SIM_HZ*3)) * (4*PI/(SIM_HZ*3)) + id*PI;
        draw_shadow(p,35*z,.48f,.65f);
        float height = (58+8*sinf(phase))*z;
        float light = shade_at(shadows,p,height);
        p.y -= height;
        p.x += 8*z*cosf(phase);
        draw_shaded_jelly(p,40*z,13*cosf(phase),phase,t.color,1,light);
        if (t.color != JELLY_PINK) {
            for (int i = 0; i < 3; ++i) {
                float a = phase*.5f+i*2*PI/3;
                Vector2 v = {p.x+28*z*cosf(a),p.y+25*z*sinf(a)};
                float r = z*(4+2*sinf(a*4));
                DrawLineEx((Vector2){v.x-r,v.y},(Vector2){v.x+r,v.y},2*z,GOLD);
                DrawLineEx((Vector2){v.x,v.y-r},(Vector2){v.x,v.y+r},2*z,GOLD);
                DrawCircleV(v,1.8f*z,WHITE);
            }
        }
    }
}

void draw_clarinet(const Game *g, const Art *art, Rectangle box, Color tint, bool preview)
{
    static const int onsets[] = {0,9,15,27,31,46,53,63};
    static const int pitch[] = {0,3,7,9,10,7,3,0};
    int slot = preview ? PREVIEW_MUSIC : SQUIDWARD;
    bool left = !preview && meal_left(g,SQUIDWARD);
    draw_actor(art,slot,box,left,tint);
    float frame = (preview ? (int)(g->clock.ticks % CLARINET_TICKS) :
                   g->clarinet_left ? CLARINET_TICKS-g->clarinet_left : g->parade_ticks)
                  + (float)g->clock.remainder;
    float z = box.height/90;
    float side = left ? -1 : 1;
    float ease = fmaxf(0,fminf(1,fminf((frame+4)/6,(CLARINET_TICKS-frame)/9)));
    int note = 0;
    while (note < 7 && frame >= onsets[note+1]) ++note;
    Vector2 grip = actor_anchor(art,slot,box,left);
    for (int i = 0; i <= note; ++i) {
        float age = (frame-onsets[i])/22;
        if (age >= 1) continue;
        Vector2 head = {grip.x+side*z*(23+age*16), grip.y+z*(4-37*age-pitch[i])};
        Color hue = i%2 ? (Color){255,214,105,255} : (Color){97,229,226,255};
        for (int pass = 0; pass < 2; ++pass) {
            Color c = fade(pass ? hue : (Color){24,43,71,255},sinf(age*PI)*ease);
            Vector2 top = {head.x+2*z,head.y-12*z};
            DrawLineEx(head,top,(pass ? 2 : 4)*z,c);
            DrawLineEx(top,(Vector2){top.x+5*z,top.y+3*z},(pass ? 2 : 4)*z,c);
            DrawCircleV(head,(pass ? 2.8f : 4)*z,c);
        }
    }
}

// Twelve hand-drawn poses, two taps and a pause. The pose clock is never
// multiplied by production speed. The 4x3 sheet keeps feet at source y=404.
static void draw_builder(const Game *g, const Art *art, Rectangle box, Color tint)
{
    static const int end[] = {7,11,14,18,20,22,25,28,30,33,36,40};
    int tick = g->clock.ticks % 40;
    int i = 0;
    while (tick >= end[i]) ++i;
    bool left = g->walkers[PATRICK].left;
    float z = box.height/390.f;
    Rectangle src = {(i%4)*384,(i/4)*416,left ? -384 : 384,416};
    Rectangle dst = {box.x+box.width*.5f-(left ? 219 : 165)*z,
                     box.y+box.height-404*z,384*z,416*z};
    if (g->day.fur_ticks[PATRICK])
        fur_sprite(art->cast,PATRICK,art->builder,src,dst,(Vector2){0},0,tint,(Vector2){77,83},false);
    else DrawTexturePro(art->builder,src,dst,(Vector2){0},0,tint);
}

static void draw_nap_body(const Game *g, const Art *art, Rectangle box, bool mask)
{
    Face face = g->moods[PATRICK].face;
    Texture2D tex = face == FACE_NORMAL ? art->people[PATRICK] : art->expressions[PATRICK][face-1];
    float h = box.height*(1+.035f*sinf(g->encounters.left*.14f));
    Rectangle src = {0,0,tex.width,tex.height}, dst = {box.x,box.y+box.height,h,box.width};
    if (!mask && g->day.fur_ticks[PATRICK])
        fur_sprite(art->cast,PATRICK,tex,src,dst,(Vector2){0},-90,WHITE,(Vector2){54,78},false);
    else DrawTexturePro(tex,src,dst,(Vector2){0},-90,WHITE);
}

static bool hover_actor(const Game *g, Rectangle box)
{
    return g->panel == NO_PANEL && g->tool == BROWSE && CheckCollisionPointRec(g->pointer,box);
}

static void actor_outline(const Game *g, const Art *art, int who, Rectangle box)
{
    float radius = 2.5f*zoom_scale(g->camera.zoom);
    for (int i = 0; i < 8; ++i) {
        Rectangle edge = box;
        edge.x += cosf(i*PI/4)*radius;
        edge.y += sinf(i*PI/4)*radius;
        draw_actor_layer(art,who,edge,encounter_left(g,who),HL_GOLD);
    }
}

// Keep the near mesh in front of Squidward, and the knot and far half
// behind him. The moving hand is the same rig socket used on real trips.
static void draw_mishap(const Game *g, const Art *art)
{
    Rectangle pat = resident_box(g,PATRICK), squid = resident_box(g,SQUIDWARD);
    bool left = encounter_left(g,PATRICK);
    float z = zoom_scale(g->camera.zoom), side = left ? -1 : 1;
    float f = mishap_frame(g), lift = snag_lift(f);
    float swing = ease(NET_CONTACT-14,NET_CONTACT,f)*(1-ease(NET_RELEASE,NET_RELEASE+17,f));
    float angle = .62f-.48f*ease(20,38,f)+.37f*ease(92,112,f);
    Vector2 hand = actor_anchor(art,PATRICK,pat,left);
    Vector2 rim = {hand.x+side*z*66*sinf(angle),hand.y-z*66*cosf(angle)};
    float head = squid.x+squid.width*.5f;
    rim.x += (head-rim.x)*swing;
    rim.y += (squid.y+squid.height*.54f-rim.y)*swing-37*z*sinf(PI*swing);
    JellyNet net = {hand,rim,z*(1+.08f*swing),.62f+.38f*swing,PATRICK};
    draw_shadow((Vector2){pat.x+pat.width*.5f,pat.y+pat.height},pat.width,.47f,1);
    draw_shadow((Vector2){head,squid.y+squid.height+z*lift},squid.width,.47f,1-.023f*lift);
    if (hover_actor(g,pat) || hover_actor(g,squid)) {
        const Shader *shader = art->cast->masking ? NULL : silhouette_shader();
        if (shader) BeginShaderMode(*shader);
        if (hover_actor(g,pat)) actor_outline(g,art,PATRICK,pat);
        if (hover_actor(g,squid)) actor_outline(g,art,SQUIDWARD,squid);
        if (shader) EndShaderMode();
    }
    draw_actor(art,PATRICK,pat,left,WHITE);
    net_snag(net,swing,false);
    draw_actor(art,SQUIDWARD,squid,!left,WHITE);
    net_snag(net,swing,true);
    float u = (f-NET_RELEASE)/14;
    if (u > 0 && u < 1) {
        for (int i = 0; i < 9; ++i) {
            float a = i*PI*2/9, size = (5+i%3*3)*z*(1-u);
            float x = head+cosf(a)*(24+26*u)*z;
            float y = squid.y+z*(26-24*u+sinf(a)*(23+22*u));
            draw_sprite(art->ui[UI_BUBBLE],(Rectangle){x-size/2,y-size/2,size,size},WHITE);
        }
    }
}

// Gary takes a place in the depth order, but never a resident or wish slot.
static void snail(const Game *g, const Art *art)
{
    Rectangle box = gary_box(g);
    float z = zoom_scale(g->camera.zoom);
    Vector2 feet = {box.x+box.width*.5f,box.y+box.height};
    if (g->gary.transfer) {
        float u = g->gary.transfer/(float)GARY_TRANSFER;
        float radius = z*(19+15*sinf(u*PI));
        draw_sprite(art->ui[UI_BUBBLE],(Rectangle){feet.x-radius,feet.y-.5f*box.height-radius,
                                                   2*radius,2*radius},fade(WHITE,.88f));
    } else draw_shadow(feet,box.width,.46f,.9f);
    if (hover_actor(g,box) && g->drag_food < 0 && pick_haunt(g,art,g->pointer) < 0) {
        const Shader *shader = silhouette_shader();
        if (shader) BeginShaderMode(*shader);
        for (int i = 0; i < 8; ++i) {
            Rectangle edge = box;
            edge.x += cosf(i*PI/4)*2*z;
            edge.y += sinf(i*PI/4)*2*z;
            draw_gary_layer(art,edge,g->gary.left,HL_GOLD);
        }
        if (shader) EndShaderMode();
    }
    draw_gary(art,box,g->gary.left,WHITE);
    if (g->gary.reaction > 0) {
        float u = 1-g->gary.reaction/(float)SIM_HZ;
        float r = (9+4*sinf(PI*u))*z;
        draw_sprite(art->ui[UI_HEART],(Rectangle){feet.x-r,box.y-(24+18*u)*z,2*r,2*r},
                    fade(WHITE,fminf(1,4*(1-u))));
    }
}

// Draw a pose and all its attachments as one unit. The light cutout reuses
// this exact pose: a bite, a raised net or a costume can extend past the rig.
static void resident_pose(const Game *g, const Art *art, int who, Rectangle box, float opacity,
                          bool doorway, bool gary_drawn)
{
    if (who == SPONGEBOB && g->day.leash.kind == LEASH_JELLY)
        draw_companion(g,art,box);
    bool outside = g->day.work[who].phase == WORK_OUTSIDE;
    if (g->receiving[who].left) draw_receiving(g,art,who,box);
    else if (g->meals[who].left > 0) draw_meal(g,art,who,box);
    else if (g->celebration_left[who]) draw_celebration(g,art,who,box,WHITE);
    else if (who == PATRICK && g->day.builder > 0) draw_builder(g,art,box,WHITE);
    else if (who == SQUIDWARD && (outside || g->clarinet_left)) draw_clarinet(g,art,box,WHITE,false);
    else if (outside) {
        if (who == PATRICK && g->moving == day_lot_index(&g->day,PATRICK_LOT)) {
            Face face = g->moods[who].face;
            Texture2D tex = face == FACE_NORMAL ? art->people[who] : art->expressions[who][face-1];
            draw_sprite(tex,box,WHITE);
        } else if (who == PATRICK) draw_lift(g,art,box,WHITE,false);
        else draw_routine(g,art,who,box,WHITE);
    } else {
        if (!doorway && hover_actor(g,box) && (g->drag_food >= 0 || pick_haunt(g,art,g->pointer) < 0)) {
            const Shader *shader = art->cast->masking ? NULL : silhouette_shader();
            if (shader) BeginShaderMode(*shader);
            actor_outline(g,art,who,box);
            if (shader) EndShaderMode();
        }
        draw_actor(art,who,box,encounter_left(g,who),fade(WHITE,opacity));
        fishing_net(g,art,who,box);
    }
    if (who == SPONGEBOB && g->day.leash.kind == LEASH_GARY && gary_drawn)
        draw_companion(g,art,box);
}

// The visitor of the winter event stands in the same order as Gary.
static void foreman(const Game *g, const Art *art)
{
    Rectangle box = stan_box(g);
    float z = zoom_scale(g->camera.zoom);
    draw_shadow((Vector2){box.x+box.width*.5f,box.y+box.height},box.width,.47f,1);
    if (hover_actor(g,box) && g->drag_food < 0) {
        const Shader *shader = silhouette_shader();
        if (shader) BeginShaderMode(*shader);
        for (int i = 0; i < 8; ++i) {
            Rectangle edge = box;
            edge.x += cosf(i*PI/4)*2.5f*z;
            edge.y += sinf(i*PI/4)*2.5f*z;
            draw_stan_layer(art,edge,g->winter.left,HL_GOLD);
        }
        if (shader) EndShaderMode();
    }
    draw_stan(art,box,g->winter.left,WHITE);
}

static void draw_ghost(const Game *g, const Art *art, int index)
{
    const Haunt h = haunt_at(g,index);
    // The light pass adds the glow once the sky has darkened the street.
    float night = night_amount(g->sky_ticks);
    float solid = h.kind >= HAUNT_KINDS ? 1 : h.kind == HAUNT_RUSTY ? 1-.3f*night : .7f;
    Rectangle box = haunt_box(g,&h);
    draw_shadow(haunt_foot(g,&h),box.width,.47f,h.opacity*(.7f-.45f*night));
    if (hover_actor(g,haunt_reach(g,&h)) && g->drag_food < 0 && pick_haunt(g,art,g->pointer) == (int)h.kind)
        draw_haunt_outline(g,art,&h,fade(HL_GOLD,h.opacity));
    draw_haunt(g,art,&h,fade(WHITE,h.opacity*solid));
    draw_haunt_dish(g,art,index,fade(WHITE,h.opacity));
}

// Residents, the snail, the foreman, then the Halloween figures.
enum { GARY = RESIDENT_COUNT, STAN, FIRST_GHOST, STREET_FIGURES = FIRST_GHOST+H_GUESTS };

static void residents(const Game *game, const Art *art, float depth, bool drawn[STREET_FIGURES])
{
    const int ghosts = haunt_count(game), people = game->mode == STORY ? RESIDENT_COUNT : 0;
    if (!people && !ghosts) return;
    // Two pedestrians passing on different sides of a street can both
    // fall between the same buildings. Paint the more distant one first.
    for (int pass = 0; pass < STREET_FIGURES; ++pass) {
        int who = -1, ghost = -1;
        float nearest = INFINITY;
        for (int i = 0; i < people; ++i) {
            if (drawn[i] || !day_present(&game->day,i) || game->day.visits[i] > 0 ||
                game->walkers[i].sign_wait || day_away(&game->day,i)) continue;
            bool bubble = depth == FLT_MAX && game->encounters.kind == GIANT_BUBBLE && encounter_holds(game,i);
            if (isfinite(depth) && !bubble && (!resident_available(game,i) || resident_foreground(game,i))) continue;
            Vector2 pos = game->walkers[i].position;
            if (pos.x+pos.y < nearest) {
                nearest = pos.x+pos.y;
                who = i;
            }
        }
        for (int i = 0; i < ghosts; ++i) {
            const Haunt h = haunt_at(game,i);
            if (drawn[FIRST_GHOST+i] || h.x+h.y >= nearest) continue;
            nearest = h.x+h.y;
            ghost = i;
        }
        const Winter *event = &game->winter;
        bool stan = people && !drawn[STAN] && event->visitor &&
                    event->position.x+event->position.y <= nearest;
        if (stan) nearest = event->position.x+event->position.y;
        if (people && !drawn[GARY] && game->gary.visible && !game->gary.transfer &&
            game->gary.position.x+game->gary.position.y <= nearest) {
            Rectangle box = gary_box(game);
            if (box.y+box.height > depth) break;
            drawn[GARY] = true;
            snail(game,art);
            if (drawn[SPONGEBOB] && game->day.leash.kind == LEASH_GARY)
                draw_companion(game,art,resident_box(game,SPONGEBOB));
            continue;
        }
        if (stan) {
            Rectangle box = stan_box(game);
            if (box.y+box.height > depth) break;
            drawn[STAN] = true;
            foreman(game,art);
            continue;
        }
        if (ghost >= 0) {
            const Haunt h = haunt_at(game,ghost);
            if (haunt_foot(game,&h).y > depth) break;
            drawn[FIRST_GHOST+ghost] = true;
            draw_ghost(game,art,ghost);
            continue;
        }
        if (who < 0) break;
        const Walker *w = &game->walkers[who];
        bool doorway = w->phase == ENTER_HOUSE || w->phase == EXIT_HOUSE;
        Rectangle box = resident_box(game, who);
        float base = box.y + box.height;
        if (base > depth) break;
        drawn[who] = true;
        Vector2 feet = {box.x + box.width/2, base};
        float opacity = 1;
        if (doorway) {
            float t = (float)w->doorway/DOOR_TICKS;
            opacity = w->phase == ENTER_HOUSE ? 1-t : t;
            float shrink = .48f * (1-opacity);
            box.x += box.width*shrink*.5f;
            box.y += box.height*shrink;
            box.width *= 1-shrink;
            box.height *= 1-shrink;
            // Bubble puff at a disconnected road end, and at the door.
            bool transfer = w->phase == ENTER_HOUSE && w->teleport;
            Vector2 from = cell_screen(game->camera,w->cell.x,w->cell.y);
            for (int i = 0; i < 7; ++i) {
                float a = 2*PI*i/7;
                float radius = (4 + i%3)*zoom_scale(game->camera.zoom);
                float spread = (w->teleport ? 55 : 36)*t*zoom_scale(game->camera.zoom);
                float dx = spread*cosf(a)-radius, dy = -spread*(1.3f+.7f*sinf(a))-radius;
                Color puff = fade(WHITE,sinf(t*PI)*.86f);
                draw_sprite(art->ui[UI_BUBBLE],(Rectangle){feet.x+dx,feet.y+dy,radius*2,radius*2},puff);
                if (transfer)
                    draw_sprite(art->ui[UI_BUBBLE],(Rectangle){from.x+dx,from.y+dy,radius*2,radius*2},puff);
            }
        }
        if (bubble_rider(game,who)) {
            Vector2 ground = cell_screen(game->camera,w->position.x,w->position.y);
            float air = fmaxf(0,(ground.y-feet.y)/box.height);
            draw_shadow(ground,box.width,.47f,fmaxf(.28f,1-.55f*air));
        } else draw_shadow(feet, box.width, .47f, opacity);
        resident_pose(game,art,who,box,opacity,doorway,drawn[GARY]);
    }
}

static bool interactive(int kind)
{
    // The Sandbox catalog omits Story-only homes, businesses, travel signs and prizes.
    if (catalog_placeable(kind) || orchard_kind(kind) || prize_kind(kind) || halloween_kind(kind) ||
        halloween_cast_kind(kind) || kind == BOTTLE_SHOOTER) return true;
    for (int lot = 0; lot < LOT_COUNT; ++lot)
        if (lot_kinds[lot] == kind) return true;
    return false;
}

static void bloom(const Game *g, const Art *art, Object o, Placement p)
{
    int pot = day_pot_at(&g->day,(Cell){o.x,o.y});
    int slot = job_slot(POTS,pot);
    if (slot < 0) return;
    Job job = g->day.kitchen.jobs[slot];
    if (job.food < 0) return;
    float z = p.dst.width/39, x = p.ground.x, y = p.dst.y+p.dst.height*.27f;
    float growth = 1.f-(float)job.ticks/day_recipe_ticks(&g->day,job.food);
    float height = (4+growth*20)*z;
    Color stem = {49,121,59,255};
    DrawLineEx((Vector2){x,y},(Vector2){x,y-height},3*z,stem);
    for (int dir = -1; dir <= 1; dir += 2) {
        float w = (4+growth*6)*z;
        Vector2 a = {x,y-2*z}, b = {x+w*dir,y-w};
        DrawLineEx(a,b,5*z,stem);
        DrawCircleV(b,3*z,stem);
        DrawLineEx(a,b,3*z,(Color){131,222,72,255});
    }
    float size = (job.ticks ? 8+18*growth : 34)*z;
    draw_sprite(art->food[job.food],(Rectangle){x-size/2,y-height-size*.8f,size,size},WHITE);
}

static void crop(const Game *g, const Art *art, int index, Placement p)
{
    int plot = 0;
    for (int i = 0; i < index; i++) plot += g->town.objects[i].kind == GARDEN;
    int slot = job_slot(FARM,plot);
    if (slot < 0) return;
    Job job = g->day.kitchen.jobs[slot];
    if (job.food < 0) return;
    int phase = job.ticks == 0 ? 2 : job.ticks <= day_recipe_ticks(&g->day,job.food)/2;
    Texture2D texture = art->crops[job.food][phase];
    float bottom = p.dst.y + p.dst.height;
    p.dst.height = p.dst.width * texture.height / texture.width;
    p.dst.y = bottom - p.dst.height;
    draw_sprite(texture, p.dst, WHITE);
}

static Texture2D lot_texture(const Game *g, const Art *art, Object o, int facing)
{
    int kind = o.kind;
    if (growing_tree(g,o)) return art->growing[kind-APPLE_TREE];
    if (kind == ROCK_HOME && rock_lift(g) > 0)
        return facing >= 2 ? art->lifted_rear : art->lifted_rock;
    return facing >= 2 ? art->rear[kind] : art->objects[kind];
}

static bool driving(const Game *g, int kind)
{
    return kind == BOATING_SCHOOL && g->mode == STORY &&
           g->day.school.kind == DRIVING && g->day.school.ticks;
}

static Rectangle animated_box(const Game *g, int kind, int facing, Rectangle box)
{
    if (kind == PINEAPPLE) return party_box(g,box);
    if (kind == ROCK_HOME && g->day.stash && g->day.work[PATRICK].phase == WORK_INSIDE) {
        // A short rummage in place. The rock never leaves the sand.
        float t = g->clock.ticks%105+g->clock.remainder;
        if (t < 24) {
            float shake = sinf(t*PI/24)*sinf(t*PI/4);
            box.x += box.width*.022f*shake;
            float squash = box.height*.023f*fabsf(shake);
            box.y += squash;
            box.height -= squash;
        }
    }
    if (driving(g,kind)) {
        // A short shudder at contact, relative to the school, not the camera.
        float recoil = lesson_pose(g).jolt;
        float direction = facing >= 2 ? -1 : 1;
        box.x += box.width*((facing & 1) ? .027f : -.027f)*recoil*direction;
        box.y -= box.width*.014f*recoil*direction;
    }
    return box;
}

// Keep the imaginary launch on the pad, behind closer buildings and passers-by.
static void rocket_smoke(const Game *g, int facing, Rectangle box)
{
    const Outing *job = &g->day.outing;
    if (g->mode != STORY || job->inside != OUTING_PAIR || job->kind != MARS_TRIP) return;
    float cycle = (float)(g->clock.ticks % (2*SIM_HZ)+g->clock.remainder)/(2*SIM_HZ);
    bool flip = facing & 1;
    float s = box.width/321;
    float x = box.x+(flip ? 227 : 94)*s;
    // Stagger six puffs per fin so both banks roll continuously while aboard.
    for (int i = 0; i < 12; ++i) {
        float age = fmodf(cycle+i/12.f,1);
        float dir = (i&1 ? -1 : 1)*(flip ? -1 : 1);
        float r = s*(22+36*age);
        Vector2 p = {x+dir*s*(18+156*age),
                     box.y+s*(486+24*sinf(PI*age)-68*age*age+9*cosf(i*4))};
        float alpha = .76f*sinf(PI*age);
        DrawCircleV(p,r,fade((Color){156,181,203,255},alpha));
        DrawCircleV((Vector2){p.x-.15f*r,p.y-.26f*r},.85f*r,fade((Color){230,241,245,255},alpha));
        DrawCircleV((Vector2){p.x-.3f*r,p.y-.58f*r},.39f*r,fade(WHITE,alpha*.8f));
    }
}

Rectangle ground_find_box(const Game *g, int kind)
{
    if ((unsigned)kind >= FIND_COUNT) return (Rectangle){0};
    Cell c = find_cell(&g->day.finds.item[kind]);
    // Finds still use one-based classic tile IDs. An absent find decodes
    // to (-1,-1), which can now be an occupied Story location.
    if (!town_inside(c)) return (Rectangle){0};
    Vector2 base = cell_screen(g->camera,c.x,c.y);
    float size = 40*zoom_scale(g->camera.zoom);
    return (Rectangle){base.x-size*.5f,base.y-size*.86f,size,size};
}

// Draw even a last-tile pickup above the scenery, but under the sky and
// local light wash. Only its silhouette cuts a hole in the ground pool.
static void ground_finds(const Game *g, const Art *art, const Shadows *shadows)
{
    if (g->mode != STORY || !g->day.finds.seed) return;
    for (int i = 0; i < FIND_COUNT; ++i) {
        if (!g->day.finds.item[i].tile) continue;
        bool wood = i == FIND_WOOD;
        Texture2D tex = art->ui[wood ? UI_DRIFTWOOD : UI_TREASURE];
        Rectangle box = ground_find_box(g,i);
        if (!texture_ok(tex) || !on_screen(box,16)) continue;
        float size = box.width;
        Vector2 base = {box.x+size*.5f,box.y+size*.86f};
        float scale = size/fmaxf(tex.width,tex.height);
        box.width = tex.width*scale;
        box.height = tex.height*scale;
        box.x += (size-box.width)*.5f;
        box.y += (size-box.height)*.5f;
        if (shadows) draw_shadow(base,size,.48f,1);
        float light = shade_at(shadows,base,.35f*size);
        draw_sprite(tex,box,ColorBrightness(WHITE,light-1));
        if (!shadows) continue;

        // A brief reflection on the clasp instead of a beacon on the sand.
        float time = (float)(g->clock.ticks % (SIM_HZ*4)+g->clock.remainder)/SIM_HZ;
        float pulse = wood ? .55f+.45f*sinf(time*PI) : fmaxf(0,1-fabsf(time-2)*3);
        Vector2 p = {base.x+size*(wood ? -.41f : .19f),base.y-size*(wood ? .65f : .27f)};
        float r = (wood ? .18f : .105f)*size*pulse;
        if (r > .5f) {
            Color shine = fade(WHITE,.82f*pulse);
            DrawEllipseV(p,r*.24f,r,shine);
            DrawEllipseV(p,r*.77f,r*.26f,shine);
        }
    }
}

static void mask_performers(const Game *g, const Art *art, float base)
{
    if (g->mode != STORY) return;
    art->cast->masking = true;
    bool snag = net_mishap(g);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!resident_available(g,i) || (snag && (i == PATRICK || i == SQUIDWARD))) continue;
        Rectangle body = resident_box(g,i);
        if (encounter_napping(g,i)) draw_nap_body(g,art,body,true);
        else if (body.y+body.height > base || resident_foreground(g,i))
            resident_pose(g,art,i,body,1,false,true);
    }
    if (snag) draw_mishap(g,art);
    if (g->day.work[SANDY].phase == WORK_SPAR) draw_sparring(g,art);
    draw_encounter_props(g,art);
    ground_finds(g,art,NULL);
    art->cast->masking = false;
}

static Placement home_placement(const Game *g, HomeSprite s)
{
    Vector2 ground = {s.box.x+s.box.width*.5f,depth_screen(g->camera,s.depth)};
    return (Placement){s.box,s.ride ? ride_ground(g,s.ride) : ground};
}

Rectangle home_barricade(const Game *g, HomeSprite s, ShopBadge badge)
{
    return barricade(home_placement(g,s),zoom_scale(g->camera.zoom),badge);
}

static ShopBadge branch_badge(const Game *g, HomeSprite s)
{
    if (!s.branch || (s.branch->construction && s.branch->station == SHAKE_BAR && s.branch->number == 2))
        return (ShopBadge){0};
    return shop_badge(g,chain_kind(s.branch->station),s.box,s.branch->facing,s.branch,false);
}

// The depth-only replay uses the same pose, billboard and sawhorse. Never
// change the shader while replaying the silhouettes for a light cutout.
static void draw_home_sprite(const Game *g, const Art *art, HomeSprite s, bool mask)
{
    Placement p = home_placement(g,s);
    if (s.fish) {
        if (!mask) draw_shadow(p.ground,s.box.width,.43f,s.opacity);
        civilian_pose(g,art,s,mask);
        return;
    }
    if (s.ride) {
        draw_ride(art,s.ride,s.box,mask);
        return;
    }
    CityId id = home_sprite_id(s);
    Object o = home_sprite_object(s);
    int facing = home_sprite_facing(s);
    float z = zoom_scale(g->camera.zoom);
    Texture2D tex = lot_texture(g,art,o,facing);
    bool selected = s.foreground || (g->panel == HOUSE_PANEL && g->house_selected == id) ||
                    (s.branch && g->branch_selected == id) || (s.pennant && g->pennant_selected == id);
    bool hovered = g->house_hover == id && !g->fish_hover;
    if (selected || hovered) {
        if (mask) outline_layers(tex,p.dst,WHITE,z,facing & 1);
        else {
            float pulse = s.foreground ? 1.5f+.4f*sinf(g->house_highlight*2*PI) : 1;
            draw_outline(tex,p.dst,selected ? HL_GOLD : HL_AQUA,z*pulse,facing & 1);
        }
    }
    const int *timer = home_sprite_timer(s);
    ShopBadge badge = branch_badge(g,s);
    if (timer && *timer)
        paint_site(g,art,p,o.kind,facing,*timer,s.branch ? branch_duration(s.branch->station) : HOUSE_BUILD,
                   hovered,s.branch ? branch_target(s.branch->station,s.branch->number) : 0,
                   city_work_queued(g->city,&g->day,timer),home_barricade(g,s,badge));
    else {
        draw_object(g,art,tex,o.kind,facing,p.dst,WHITE,branch_cooking(s.branch));
        if (grill_marquee(s.branch)) draw_marquee(art,p.dst,facing,s.branch->opening,WHITE);
    }
    if (!mask && s.branch) draw_shop_badge(g,art,badge,WHITE,false);
}

void draw_home_blockers(const Game *g, const Art *art, HomeView view, Rectangle area, int index)
{
    int64_t depth = index < 0 ? INT64_MIN : object_depth(&g->town,index);
    for (size_t i = view.count; i > 0; --i) {
        HomeSprite s = view.items[i-1];
        if (index == MASK_FOREGROUND && (!s.foreground || !s.fish)) break;
        if (before_lot(s,depth)) break;
        if (CheckCollisionRecs(s.box,area)) draw_home_sprite(g,art,s,true);
    }
}

// Depth-only pass. Reuse the current poses, cropped plants, signs and
// swimming silhouettes rather than punching rectangular holes in the lawn.
// from is the first thing that stays lit, or NULL to cut out everything.
static void light_blockers(const Game *g, const Art *art, Rectangle box, const DepthKey *from, float base)
{
    const Town *town = &g->town;
    float z = zoom_scale(g->camera.zoom);
    Rectangle region = {box.x-8*z,box.y-8*z,box.width+16*z,box.height+16*z};
    if (!from) draw_scenery(g,art);
    SceneryHit clutter[CLUTTER_MAX];
    for (int i = boardwalk_clutter(g,art,region,true,clutter); i-- > 0;)
        if (!from || clutter_depth(clutter[i]) > from->depth)
            draw_sprite(art->objects[clutter[i].kind],clutter[i].box,WHITE);
    for (int i = 0; i < town->count; ++i) {
        if (i == g->moving || (from && !key_before(*from,depth_key(town,i)))) continue;
        Object o = town->objects[i];
        int facing = town->flipped[i];
        Placement p = place_object(g,art,o,facing);
        if (driving(g,o.kind)) draw_driving_mask(g,art,o,town_footprint(town,footprints,i).w,facing);
        if (o.kind != GARDEN && o.kind != FLOWER_POT && !CheckCollisionRecs(region,p.dst)) continue;
        Texture2D tex = lot_texture(g,art,o,facing);
        if (interactive(o.kind) && (i == g->selected || i == g->hovered))
            outline_layers(tex,p.dst,WHITE,z,facing & 1);
        int site = construction_site(g,o.kind);
        if (site >= 0) draw_site(g,art,p,i,site,z);
        else {
            draw_object(g,art,tex,o.kind,facing,animated_box(g,o.kind,facing,p.dst),WHITE,
                        grill_cooking(g,o.kind));
            if (g->mode == STORY && o.kind == GARDEN) crop(g,art,i,p);
            if (g->mode == STORY && o.kind == FLOWER_POT) bloom(g,art,o,p);
        }
    }
    if (g->mode == STORY && g->gary.visible) {
        Rectangle pet = gary_box(g);
        if (pet.y+pet.height > base) draw_gary_layer(art,pet,g->gary.left,WHITE);
    }
    if (g->mode == STORY && g->winter.visitor) {
        Rectangle stan = stan_box(g);
        if (stan.y+stan.height > base) draw_stan_layer(art,stan,g->winter.left,WHITE);
    }
    mask_performers(g,art,base);
    // Lighting changes color only; the depth cutout needs just the alpha.
    Vector2 sign;
    if (quiet_sign_base(g,&sign) && sign.y > base) draw_quiet_sign(g,art,NULL,sign);
    draw_jellies(g,NULL);
    fishing_targets(g,NULL);
}

void draw_light_blockers(const Game *g, const Art *art, Rectangle box, int index)
{
    if (index == MASK_FOREGROUND) {
        mask_performers(g,art,INFINITY);
        return;
    }
    float base = -INFINITY;
    if (index < 0) light_blockers(g,art,box,NULL,base);
    else {
        DepthKey lot = depth_key(&g->town,index);
        base = depth_screen(g->camera,lot.depth);
        light_blockers(g,art,box,&lot,base);
    }
    // The three living visitors also cut out light on the ground and
    // the painted windows behind them. Ghosts let the light through.
    art->cast->masking = true;
    for (int i = 0; i < haunt_count(g); ++i) {
        const Haunt h = haunt_at(g,i);
        if (h.kind < HAUNT_KINDS || h.opacity <= 0 || haunt_foot(g,&h).y <= base) continue;
        draw_haunt(g,art,&h,WHITE);
        draw_haunt_dish(g,art,i,WHITE);
    }
    art->cast->masking = false;
}

// Everything in front of a figure on the street, other ghosts included.
void draw_haunt_blockers(const Game *g, const Art *art, HomeView homes, int index)
{
    const Haunt h = haunt_at(g,index);
    const Rectangle box = haunt_reach(g,&h);
    const double depth = 2.*(h.x+h.y);
    const DepthKey here = {(int64_t)ceil(depth),-1};
    light_blockers(g,art,box,&here,haunt_foot(g,&h).y);
    for (size_t i = homes.count; i > 0; --i) {
        HomeSprite s = homes.items[i-1];
        if (!s.foreground && s.depth < depth) break;
        if (CheckCollisionRecs(s.box,box)) draw_home_sprite(g,art,s,true);
    }
    art->cast->masking = true;
    for (int i = 0; i < haunt_count(g); ++i) {
        const Haunt other = haunt_at(g,i);
        const float there = other.x+other.y, near = h.x+h.y;
        if (other.opacity <= 0 || there < near || (there == near && i <= index)) continue;
        draw_haunt(g,art,&other,WHITE);
        draw_haunt_dish(g,art,i,WHITE);
    }
    art->cast->masking = false;
}

/* ---- public ------------------------------------------------------------ */

static void sign_walk(const Game *g, const Art *art, Vector2 sign, bool behind)
{
    if (g->mode != STORY) return;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        float step = lagoon_gate(g,who);
        if (step <= 0) continue;
        Rectangle box = resident_box(g,who);
        Vector2 feet = {box.x+box.width*.5f,box.y+box.height};
        if ((feet.y <= sign.y) != behind) continue;
        bool home = lagoon_busy(&g->day,who) && g->day.lagoon.phase == LAGOON_RETURN;
        bool left = home ? feet.x < sign.x : feet.x > sign.x;
        float opacity = fminf(1,step/9);
        draw_shadow(feet,box.width,.47f,opacity);
        draw_actor(art,who,box,left,fade(WHITE,opacity));
    }
}

// The piece under the pointer, or in the open panel.
static bool clearing_marked(const Game *g)
{
    return g->mode == STORY && g->tool == BROWSE && !g->cake.preview &&
           (g->panel == CLEAR_PANEL || g->panel == NO_PANEL) &&
           g->clear_kind >= KELP && g->clear_kind < KIND_COUNT;
}

static void draw_clutter(const Game *g, const Art *art, const Strip *strip, SceneryHit s)
{
    const Cell marked = g->clear_cell;
    bool gold = false;
    for (int i = 0; g->tool == CLEAR_BRUSH && i < g->brush.count; ++i)
        gold |= g->brush.items[i].cell.x == s.cell.x && g->brush.items[i].cell.y == s.cell.y;
    bool aqua = clearing_marked(g) && s.kind == g->clear_kind && s.cell.x == marked.x && s.cell.y == marked.y;
    gold |= aqua && (g->panel == CLEAR_PANEL || g->find_left > 0);
    Texture2D tex = art->objects[s.kind];
    if (gold || aqua) draw_outline(tex,s.box,gold ? HL_GOLD : HL_AQUA,zoom_scale(g->camera.zoom),false);
    draw_sprite(tex,s.box,boardwalk_owned(strip,s.cell) ? WHITE : boardwalk_dim(g->sky_ticks));
}

void draw_town(const Game *game, const Art *art)
{
    static DepthKey order[MAX_OBJECTS];
    const Town *town = &game->town;
    const float scale = zoom_scale(game->camera.zoom);

    if (clearing_marked(game) && !deck_debris(game->clear_kind)) {
        SceneryHit hit;
        if (scenery_piece(game,art,game->clear_cell,game->clear_part,&hit) && hit.kind == game->clear_kind) {
            bool selected = game->panel == CLEAR_PANEL || game->find_left > 0;
            Texture2D tex = art->objects[hit.kind];
            draw_outline(tex,hit.box,selected ? HL_GOLD : HL_AQUA,scale,hit.mirror);
            Rectangle src = {0,0,hit.mirror ? -tex.width : tex.width,tex.height};
            DrawTexturePro(tex,src,hit.box,(Vector2){0},0,WHITE);
        }
    }

    if (game->mode == STORY && day_built(&game->day,SCHOOL_LOT)) {
        int i = day_lot_index(&game->day,SCHOOL_LOT);
        if (i >= 0 && i < town->count && i != game->moving)
            draw_course(game,town->objects[i],town_footprint(town,footprints,i).w,town->flipped[i],false);
    }
    if (game->grid || game->tool != BROWSE) draw_grid(game);
    if (game->tool == CLEAR_BRUSH) {
        for (int i = 0; i < game->brush.count; ++i) {
            ClearingJob item = game->brush.items[i];
            SceneryHit hit;
            if (deck_debris(item.kind) || !scenery_piece(game,art,item.cell,item.part,&hit)) continue;
            Texture2D tex = art->objects[hit.kind];
            draw_outline(tex,hit.box,HL_GOLD,zoom_scale(game->camera.zoom),hit.mirror);
            draw_facing(tex,hit.mirror,hit.box,WHITE);
        }
    }
    if (game->tool == ROADS) draw_road_hover(game);
    if (game->tool == BROWSE && game->grid && game->over_world && game->hovered < 0 && !game->house_hover &&
        town_land(game, game->hover_cell)) {
        Vector2 q[4];
        diamond(game->camera, game->hover_cell.x, game->hover_cell.y, 1, 1, q);
        draw_diamond(q, fade(HL_AQUA, .38f), (Color){22, 143, 166, 255}, 2);
    }

    const int n = depth_order(town, order);
    HomeView homes = scene_homes(game,art);
    Shadows shadows;
    draw_scene_shadows(&shadows,game,art,homes);

    // Keep an origin ghost for long moves. Hiding it under a nearby preview
    // prevents the previous sign, doorway or chimney showing through a turn.
    int hidden = -1;
    if (game->tool == PLACE && kind_ok(game->preview.kind) && game->moving >= 0 && game->moving < town->count &&
        (game->pinned || game->over_world)) {
        Object from = town->objects[game->moving], to = game->preview;
        Footprint old = town_footprint(town,footprints,game->moving);
        Footprint next = preview_footprint(game);
        int64_t dx = (int64_t)from.x-to.x, dy = (int64_t)from.y-to.y;
        if (dx < next.w && dy < next.h && dx > -old.w && dy > -old.h) hidden = game->moving;
    }

    // Shadows first so neighbours never darken a sprite drawn earlier.
    for (size_t i = 0; i < homes.count; ++i) {
        HomeSprite s = homes.items[i];
        if (s.fish || !on_screen(s.box,64)) continue;
        float contact = s.ride ? ride_contact(s.ride->kind) : catalog[home_sprite_object(s).kind].shadow;
        draw_shadow(home_placement(game,s).ground,s.box.width,contact,1);
    }
    for (int i = 0; i < n; i++) {
        const int index = order[i].index;
        if (index == hidden) continue;
        const Object o = town->objects[index];
        const Placement p = place_object(game,art,o,town->flipped[index]);
        // The scalloped sand belongs to the lot, not the airborne dome.
        Rectangle base = p.dst;
        base.y = p.ground.y-catalog[o.kind].anchor*base.height;
        if (!on_screen(base, 64.0f)) continue;
        const bool natural = !interactive(o.kind);
        const float strength = index == game->moving ? 0.35f : natural ? 0.55f : 1.0f;
        draw_shadow(p.ground, p.dst.width, catalog[o.kind].shadow, strength);
        if (o.kind == ROCK_HOME && rock_lift(game) > 0)
            draw_facing(art->rock_sand,town->flipped[index] & 1,base,fade(WHITE,.65f));
    }

    bool drawn[STREET_FIGURES] = {false};
    Vector2 sign;
    bool sign_pending = quiet_sign_base(game,&sign);
    const Strip strip = boardwalk_state(game);
    SceneryHit clutter[CLUTTER_MAX];
    const int pieces = boardwalk_clutter(game,art,view_bounds(),true,clutter);
    // Merge the three ordered streams without reserving any Town slots.
    size_t next = 0;
    int piece = 0;
    for (int i = 0; i < n || next < homes.count || piece < pieces;) {
        bool home = next < homes.count && (i == n || before_lot(homes.items[next],order[i].depth));
        double depth = home ? homes.items[next].depth : i < n ? (double)order[i].depth : INFINITY;
        // At a tie, crates come right before the Story lots.
        int64_t row = piece < pieces ? clutter_depth(clutter[piece]) : 0;
        bool solid = piece < pieces && (home ? !before_lot(homes.items[next],row) : (double)row <= depth);
        if (solid) depth = (double)row;
        else if (home && homes.items[next].foreground) break;
        // Interleave with the footprint center even when the sprite sits
        // off-center inside a school course or rises off the sand.
        float base = depth_screen(game->camera,depth);
        if (sign_pending && sign.y <= base) {
            residents(game,art,sign.y,drawn);
            draw_quiet_sign(game,art,&shadows,sign);
            sign_pending = false;
        }
        residents(game, art, base, drawn);
        if (solid) {
            draw_clutter(game,art,&strip,clutter[piece++]);
            continue;
        }
        if (home) {
            HomeSprite s = homes.items[next++];
            if (on_screen(s.box,24)) draw_home_sprite(game,art,s,false);
            continue;
        }
        const int index = order[i++].index;
        if (index == hidden) continue;
        const Object o = town->objects[index];
        int flipped = town->flipped[index];
        const Texture2D tex = lot_texture(game,art,o,flipped);
        if (!texture_ok(tex)) continue;
        const Placement p = place_object(game,art,o,flipped);
        bool lesson = driving(game,o.kind) ||
                      (o.kind == MUSEUM && game->mode == STORY &&
                       game->day.school.kind == FIELD_TRIP && game->day.school.travel > 0);
        bool flying = o.kind == BOTTLE_SHOOTER && game->mode == STORY && game->winter.flight && index != game->moving;
        if (flying) draw_bottle(game,art,p.dst,flipped); // It leaves from behind the rim of the tube.
        if (!on_screen(p.dst,lesson ? 280*scale : o.kind == GOO_SIGN ? 110*scale : 16.0f)) continue;

        if (interactive(o.kind) && index != game->moving) {
            if (index == game->selected) draw_outline(tex,p.dst,HL_GOLD,scale,flipped & 1);
            else if (index == game->hovered) draw_outline(tex,p.dst,HL_AQUA,scale,flipped & 1);
        }
        int lot = construction_site(game,o.kind);
        if (lot >= 0 && index != game->moving) {
            draw_site(game,art,p,index,lot,scale);
            continue;
        }

        Color tint = WHITE;
        if (index == game->moving) tint = (Color){ 200, 215, 230, 105 };
        else if (!interactive(o.kind)) tint = (Color){ 232, 240, 244, 235 };
        bool dancing = o.kind == PINEAPPLE && index != game->moving && party_active(game);
        Rectangle box = index == game->moving ? p.dst : animated_box(game,o.kind,flipped,p.dst);
        if (lesson && flipped >= 2) draw_school_trip(game,art);
        if (o.kind == GOO_SIGN) sign_walk(game,art,p.ground,true);
        bool cooking = grill_cooking(game,o.kind);
        draw_object(game,art,tex,o.kind,flipped,box,tint,cooking);
        ShopBadge badge = shop_badge(game,o.kind,box,flipped,NULL,false);
        draw_shop_badge(game,art,badge,tint,false);
        if (index != game->moving && o.kind == ROCKET) rocket_smoke(game,flipped,box);
        if (index != game->moving && o.kind == WITCH_CAULDRON) draw_brew(game,flipped,box,1);
        if (o.kind == GOO_SIGN) sign_walk(game,art,p.ground,false);
        if (lesson && flipped < 2) draw_school_trip(game,art);
        if (dancing && night_amount(game->sky_ticks) <= .08f) draw_party(game,box,flipped & 1);
        if (game->mode == STORY && o.kind == GARDEN && index != game->moving) crop(game, art, index, p);
        if (game->mode == STORY && o.kind == FLOWER_POT && index != game->moving) bloom(game,art,o,p);

        if (index == game->selected && index != game->moving && catalog_placeable(o.kind)) {
            // Gentle warm sheen so the selection reads even when partly covered.
            BeginBlendMode(BLEND_ADDITIVE);
            draw_object(game,art,tex,o.kind,flipped,p.dst,(Color){60,46,14,255},cooking);
            EndBlendMode();
        }
    }

    if (sign_pending) {
        residents(game,art,sign.y,drawn);
        draw_quiet_sign(game,art,&shadows,sign);
    }
    draw_jellies(game,&shadows);
    draw_released_jelly(game);
    if (game->gary.visible && game->gary.transfer) snail(game,art);
    fishing_targets(game,&shadows);
    // Finish the street even when the last pedestrian is closer than every
    // building. The nap stays easy to click above scenery, but receives the
    // same sky, window and streetlamp light as the walk into and out of it.
    residents(game,art,FLT_MAX,drawn);
    if (encounter_napping(game,PATRICK)) {
        Rectangle box = resident_box(game,PATRICK);
        draw_shadow((Vector2){box.x+box.width/2,box.y+box.height},box.width,.47f,1);
        draw_nap_body(game,art,box,false);
        drawn[PATRICK] = true;
    }
    if (game->mode == STORY && game->day.school.ticks && game->day.school.kind == COMPLAINT)
        draw_school_trip(game,art);
    if (net_mishap(game)) {
        drawn[PATRICK] = drawn[SQUIDWARD] = true;
        draw_mishap(game,art);
    }
    ground_finds(game,art,&shadows);
    // Interactive poses still come in front of buildings, but light the
    // whole performance together, including food, costumes, nets and pets.
    residents(game, art, INFINITY, drawn);
    if (game->day.work[SANDY].phase == WORK_SPAR) draw_sparring(game,art);
    draw_encounter_props(game,art);
    // Follow and Find keep one target above even a dense block of towers.
    for (; next < homes.count; ++next)
        if (on_screen(homes.items[next].box,24)) draw_home_sprite(game,art,homes.items[next],false);
    if (game->mode == STORY && game->tool == PLACE && game->preview.kind == BOATING_SCHOOL &&
        (game->pinned || game->over_world))
        draw_course(game,game->preview,campus_size(game,game->preview,game->preview_flipped),
                    game->preview_flipped,true);
    draw_scene_lighting(game,art,homes);
    draw_snow(game,art); // Below bubbles, coins and markers, so it never hides one.
    draw_encounters(game,art);
    draw_rents(game,art,homes);
    free_home_view(homes);
    if (game->tool == RELOCATE && game->house_hover) {
        HomeSprite s = {.home=city_address(game->city,game->house_hover),
                        .branch=city_location(game->city,game->house_hover),
                        .pennant=city_pennant_by_id(game->city,game->house_hover)};
        if (home_sprite_id(s) && (!s.pennant || s.pennant->placed)) {
            Object o = home_sprite_object(s);
            Footprint fp = oriented(footprints[o.kind],home_sprite_facing(s));
            Vector2 q[4];
            diamond(game->camera,o.x,o.y,fp.w,fp.h,q);
            draw_diamond(q,fade(HL_AQUA,.22f),HL_AQUA,3);
        }
    }
    if (game->tool == RELOCATE && game->hovered >= 0) {
        Object o = town->objects[game->hovered];
        Footprint f = town_footprint(town,footprints,game->hovered);
        Vector2 q[4];
        diamond(game->camera, o.x, o.y, f.w, f.h, q);
        draw_diamond(q, fade(HL_AQUA, .22f), HL_AQUA, 3);
    }
    if (game->tool == PLACE) draw_placement(game, art);
    if (game->bubbles) draw_bubbles(game, art);
}

static bool mask_hit(const Image *mask, Rectangle dst, Vector2 point, bool flipped)
{
    if (!mask->data || mask->width <= 0 || mask->height <= 0) return true;
    int x = (int)((point.x - dst.x) / dst.width * (float)mask->width);
    int y = (int)((point.y - dst.y) / dst.height * (float)mask->height);
    if (x < 0 || y < 0 || x >= mask->width || y >= mask->height) return false;
    if (flipped) x = mask->width-1-x;
    unsigned char a;
    if (mask->format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8)
        a = ((const unsigned char *)mask->data)[((size_t)y * (size_t)mask->width + (size_t)x) * 4 + 3];
    else
        a = GetImageColor(*mask, x, y).a;
    return a >= 48;
}

bool home_sprite_hit(const Game *g, const Art *art, HomeSprite s, Vector2 point)
{
    if (!s.home && !s.branch && !s.pennant) return false;
    if (s.fish) return civilian_hit(g,art,s,point);
    const int *timer = home_sprite_timer(s);
    if (timer && *timer) {
        Rectangle sign = home_barricade(g,s,branch_badge(g,s));
        if (CheckCollisionPointRec(point,sign)) return true;
    }
    if (!CheckCollisionPointRec(point,s.box)) return false;
    int facing = home_sprite_facing(s);
    if (grill_marquee(s.branch) && !s.branch->construction && art->marquee_mask.data) {
        Rectangle atlas = s.box;
        atlas.x -= (facing & 1)*s.box.width;
        atlas.width *= 2;
        atlas.height *= 2;
        if (mask_hit(&art->marquee_mask,atlas,point,false)) return true;
        atlas.y -= s.box.height;
        if (s.branch->opening && mask_hit(&art->marquee_mask,atlas,point,false)) return true;
    }
    return mask_hit(object_mask(g,art,home_sprite_object(s),facing),s.box,point,facing & 1);
}

static int pick_lot(const Game *game, const Art *art, Vector2 point, int64_t *depth)
{
    *depth = INT64_MIN; // The school course is on the ground behind every sprite.
    // The out-of-window pointer sentinel is in screen space. Its namesake
    // in world space is a normal tile, including when a shop spans (0,0).
    if (!isfinite(point.x) || !isfinite(point.y) || (point.x == -1 && point.y == -1)) return -1;
    SceneryHit crate;
    if (pick_clutter(game,art,point,&crate)) *depth = clutter_depth(crate);
    static DepthKey order[MAX_OBJECTS];
    const int n = depth_order(&game->town, order);
    for (int i = n - 1; i >= 0 && order[i].depth >= *depth; i--) { // Frontmost first.
        const int index = order[i].index;
        const Object o = game->town.objects[index];
        if (!interactive(o.kind)) continue;
        int flipped = game->town.flipped[index];
        const Placement p = place_object(game,art,o,flipped);
        bool sign = construction_site(game,o.kind) >= 0 &&
                    CheckCollisionPointRec(point,barricade(p,zoom_scale(game->camera.zoom),(ShopBadge){0}));
        if (sign || (CheckCollisionPointRec(point,p.dst) &&
                     mask_hit(object_mask(game,art,o,flipped),p.dst,point,flipped & 1))) {
            *depth = order[i].depth;
            return index;
        }
    }
    if (*depth == INT64_MIN && game->mode == STORY && day_placed(&game->day,SCHOOL_LOT)) {
        int i = town_at(&game->town,footprints,screen_cell(game->camera,point));
        if (i >= 0 && game->town.objects[i].kind == BOATING_SCHOOL) return i;
    }
    return -1;
}

static bool resident_in_front(const Game *g, Vector2 point, float base)
{
    if (g->gary.visible) {
        Rectangle b = gary_box(g);
        if ((g->gary.transfer || b.y+b.height > base) && CheckCollisionPointRec(point,b)) return true;
    }
    if (g->mode == STORY && g->winter.visitor) {
        Rectangle b = stan_box(g);
        if (b.y+b.height > base && CheckCollisionPointRec(point,b)) return true;
    }
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!resident_available(g,i)) continue;
        Rectangle b = resident_box(g,i);
        if (CheckCollisionPointRec(point,b) && (resident_foreground(g,i) || b.y+b.height > base)) return true;
    }
    return false;
}

static int front_haunt(const Game *g, const Art *art, Vector2 point, float *row)
{
    *row = -INFINITY;
    int guest = -1;
    for (int i = 0; i < haunt_count(g); ++i) {
        const Haunt h = haunt_at(g,i);
        // Equal rows paint later guests on top, then the lot at that row.
        if (h.x+h.y < *row || !haunt_hit(g,art,&h,point)) continue;
        *row = h.x+h.y;
        guest = h.kind;
    }
    return guest;
}

static bool walker_in_front(const Game *g, const Art *art, Vector2 point, float base)
{
    float row;
    return resident_in_front(g,point,base) ||
           (front_haunt(g,art,point,&row) >= 0 && depth_screen(g->camera,2.*row) > base);
}

static CityId pick_address(const Game *g, const Art *art, Vector2 point, int64_t lot, bool *fish)
{
    // Include the sign overhang at minimum zoom and the bubble above the roof.
    Rectangle area = {point.x-68,point.y-68,136,140};
    if (g->tool == BROWSE && city_branch_count(g->city)) area.height += RENT_RISE;
    HomeView near = visible_homes(g,art,area);
    HomeSprite hit = {0};
    for (size_t i = near.count; i > 0; --i) {
        HomeSprite s = near.items[i-1];
        if (rent_hit(g,near,s,point) || (s.foreground && home_sprite_hit(g,art,s,point))) {
            hit = s;
            break;
        }
        if (home_sprite_id(hit) || before_lot(s,lot) || !home_sprite_hit(g,art,s,point)) continue;
        if (!walker_in_front(g,art,point,depth_screen(g->camera,s.depth))) hit = s;
    }
    free_home_view(near);
    if (fish) *fish = hit.fish;
    return home_sprite_id(hit);
}

int pick_haunt(const Game *g, const Art *art, Vector2 point)
{
    if (point.x == -1 && point.y == -1) return -1;
    float depth;
    int guest = front_haunt(g,art,point,&depth);
    if (guest < 0 || resident_in_front(g,point,depth_screen(g->camera,2.*depth))) return -1;
    int64_t lot;
    pick_lot(g,art,point,&lot);
    if (lot >= 2.*depth || (has_city_sprites(g) && pick_address(g,art,point,lot,NULL))) return -1;
    return guest;
}

CityId pick_house(const Game *g, const Art *art, Vector2 point, bool *fish)
{
    if (fish) *fish = false;
    if (!has_city_sprites(g) || !isfinite(point.x) || !isfinite(point.y) ||
        (point.x == -1 && point.y == -1)) return 0;
    int64_t depth;
    pick_lot(g,art,point,&depth);
    return pick_address(g,art,point,depth,fish);
}

int pick_object(const Game *g, const Art *art, Vector2 point)
{
    int64_t depth;
    int i = pick_lot(g,art,point,&depth);
    float row;
    if (i >= 0 && g->tool == BROWSE && front_haunt(g,art,point,&row) >= 0 && 2.*row > depth) return -1;
    if (i >= 0 && has_city_sprites(g) && pick_address(g,art,point,depth,NULL)) return -1;
    return i;
}
