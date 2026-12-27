#include "signage.h"
#include "catalog.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>

// Inclusive columns in the original atlas crop. Track the middle of each
// inscription, allowing for the bow of cylindrical walls and round signs.
typedef struct {
    int kind, left, right;
    float middle, radius, slope, bow;
} Label;

static const Label labels[] = {
    {SIGNAGE_STADIUM, 374, 436, 313, 12, -.5f, -.0035f},
    {KRUSTY_KRAB, 56, 94, 61, 12, -.5f, 0},
    {KRUSTY_KRAB, 29, 137, 98, 27, -.5f, 0},
    {KRUSTY_KRAB, 48, 120, 150, 26, -.5f, 0},
    {KRUSTY_KRAB, 568, 637, 388, 18, .45f, 0},
    {SEED_SHOP, 422, 508, 198, 20, -.5f, 0},
    {SEED_SHOP, 418, 515, 245, 26, -.5f, 0},
    {BAKERY, 152, 375, 289, 29, -.224f, -.004f},
    {CHUM_BUCKET, 110, 262, 344, 47, -.25f, -.0025f},
    {FLOWER_SHOP, 187, 306, 103, 37, -.5f, 0},
    {PERFUME_SHOP, 164, 215, 352, 16, -.34f, 0},
    {JUICE_BAR, 217, 302, 51, 19, -.242f, .011f},
    {JUICE_BAR, 227, 281, 126, 18, -.5f, .009f},
    {KELPSHAKE, 88, 311, 410, 36, 0, 0},
    {ICE_CREAM, 241, 270, 117, 18, -.5f, 0},
    {MARKET, 136, 380, 184, 53, -.5f, 0},
    {BOATING_SCHOOL, 214, 372, 130, 61, -.5f, 0},
    {HOSPITAL, 341, 441, 298, 13, -.5f, 0},
    {POLICE_STATION, 187, 390, 154, 17, -.5f, 0},
    {POLICE_STATION, 322, 386, 236, 15, -.5f, 0},
    {GYM, 308, 482, 260, 56, -.5f, 0},
    {CINEMA, 300, 340, 223, 11, .5f, 0},
    {CINEMA, 308, 336, 307, 71, .5f, 0},
    {CINEMA, 340, 406, 416, 5, -.5f, 0},
    {JAIL, 389, 553, 96, 36, -.5f, 0},
    {MUSEUM, 539, 630, 112, 62, .5f, 0},
    {BUBBLE_STAND, 33, 145, 58, 18, -.5f, 0},
    {NET_STORE, 116, 284, 100, 31, -.5f, 0},
    {GOO_SIGN, 36, 211, 160.25f, 66, -.5f, 0},
    {TICKI_SIGN, 44, 201, 105, 23, 0, 0},
    {TICKI_SIGN, 40, 199, 177, 21, 0, 0},
    {TICKI_SIGN, 75, 174, 235, 13, 0, 0},
    {LIFEGUARD_TOWER, 150, 238, 186, 9, -.5f, 0},
    // Keep the arrows facing with the boards.
    {MUSSEL_SIGN, 53, 204, 134.25f, 26, .5f, 0},
    {MUSSEL_SIGN, 75, 189, 189, 24, .5f, 0},
    {FIELDS_SIGN, 15, 114, 70.25f, 21, .5f, 0},
    {SIGN, 56, 155, 70, 14, 0, .005f},
    {SIGN, 53, 155, 173, 15, 0, -.005f},
    // MANIAC is deliberately upside down for the poster's 180-degree reveal.
    {WANTED_POSTER, 33, 257, 75, 36, 0, 0},
    {WANTED_POSTER, 41, 231, 289, 23, 0, 0},
    {JELLY_STAND, 398, 455, 213, 12, -.46f, 0},
    {JELLY_STAND, 404, 454, 245, 7, -.44f, 0},
    {SALTY_SPITOON, 87, 130, 60.5f, 17.4f, -.54f, 0},
    {SALTY_SPITOON, 75, 164, 97.1f, 23, -.54f, .002f},
    {SALTY_SPITOON, 67, 179, 143.2f, 21.9f, -.54f, 0},
};

// ICE and REAM trade boards either side of the central C. Reflect about
// the bisector of the two board directions in the original frame.
static void swap_boards(Image flipped, Image source)
{
    if (source.width < 360 || source.height < 220) return;
    Color *out = flipped.data;
    const Color *pixels = source.data;
    int w = source.width;
    for (int y = 85; y <= 210; y++) {
        for (int x = 170; x <= 354; x++) {
            bool left = x < 260;
            int dx = x - (left ? 201 : 311), dy = y - (left ? 169 : 118);
            int across = left ? 2*dx + dy : 2*dy - dx;
            int along = left ? dx - 2*dy : 2*dx + dy;
            if (abs(across) > 34 || abs(along) > 85) continue;
            int u = (left ? 311 : 201) + (int)roundf((3*dy - 4*dx)*.2f);
            int v = (left ? 118 : 169) + (int)roundf((3*dx + 4*dy)*.2f);
            Color *dst = &out[y*w + w-1-x];
            Color ink = pixels[v*w+u];
            ink.a = dst->a;
            *dst = ink;
        }
    }
}

// Red or yellow ink and its soft edge, on Kevin's purple cloth or a white tube.
static bool printed(Color c)
{
    return c.r > c.b+20 || c.r > 2*c.g;
}

// Kevin's three tubes lie flat on the counter. A shear would smear their
// small print, so reflect just the ink along each tube.
static void turn_tubes(Image flipped, Image source)
{
    static const Vector2 middle[] = {{143.5f,248.4f}, {146,280}, {169,299}};
    if (source.width < 578 || source.height < 438) return;
    Color *out = flipped.data;
    const Color *pixels = source.data;
    int w = source.width;
    for (int i = 0; i < 3; i++) {
        int cx = (int)middle[i].x, cy = (int)middle[i].y;
        for (int y = cy-14; y <= cy+14; y++) {
            for (int x = cx-20; x <= cx+20; x++) {
                float dx = x-middle[i].x, dy = y-middle[i].y;
                float along = (dx-dy)/1.6f, across = dy+.6f*along;
                if (fabsf(along) > 14 || fabsf(across) > 4) continue;
                Color *dst = &out[y*w + w-1-x];
                Color ink = pixels[(int)roundf(y+1.2f*along)*w + (int)roundf(x-2*along)];
                if (!printed(ink) && !printed(*dst)) continue;
                if (!printed(ink)) ink = (Color){238,238,238,255};
                ink.a = dst->a;
                *dst = ink;
            }
        }
    }
}

// The Spitoon's black brushwork, within reach pixels.
static bool brushed(Image source, int x, int y, int reach)
{
    const Color *p = source.data;
    for (int v = y-reach; v <= y+reach; ++v)
        for (int u = x-reach; u <= x+reach; ++u) {
            if (u < 0 || v < 0 || u >= source.width || v >= source.height) continue;
            Color c = p[v*source.width+u];
            if (c.r <= 34 && c.g <= 34 && !c.b) return true;
        }
    return false;
}

// How much of a pixel it covers. The seams between the planks are as dark as
// the soft edge of a stroke, so an edge only counts beside solid black.
static float brushwork(Image source, int x, int y)
{
    if (brushed(source,x,y,0)) return 1;
    return brushed(source,x,y,1) ? fmaxf(0,1-((Color *)source.data)[y*source.width+x].g/221.f) : 0;
}

// The board without its lettering: two upright seams, and a slanted one behind the Y.
static Color planks(int x, int y)
{
    static const Color across[] = {{34,68,0,255},{119,145,0,255},{212,238,17,255},{204,221,0,255},{204,221,0,255}};
    float away = fminf(fabsf(x-100.6f+.0145f*y),fabsf(x-138+.018f*y));
    if (x > 138 && x < 181) away = fminf(away,.92f*fabsf(y-87.3f+.417f*(x-142)));
    int step = (int)fminf(away,3);
    return ColorLerp(across[step],across[step+1],fminf(away,3)-step);
}

// Where a border or foreground prop overlaps a label, move just the ink.
// Fill vacated strokes with the local backing color.
static Color lettering(int kind, Color old, Color ink)
{
    switch (kind) {
    case PERFUME_SHOP:
        // Only reverse the dark pink ink inside the slanted gold pendant.
        if (ink.b < 50 || ink.g > 100)
            return old.b >= 50 && old.g <= 100 ? (Color){255,221,68,255} : old;
        break;
    case WANTED_POSTER:
        // The curled corner and thumbtack graze the lettering.
        if (ink.r <= ink.g + 10)
            return old.r <= old.g + 10 ? old : (Color){255,251,239,255};
        break;
    case FIELDS_SIGN:
        if (ink.b > ink.r || ink.g >= 185)
            return old.b > old.r || old.g >= 185 ? old : (Color){204,187,119,255};
        break;
    case GOO_SIGN:
        if (ink.r >= 220 && ink.g <= 119 && !ink.b)
            return old.r >= 220 && old.g <= 119 && !old.b ? old : (Color){238,119,0,255};
        break;
    case KRUSTY_KRAB:
        if (ink.b > 205 && old.b > 205) return old;
        break;
    case CHUM_BUCKET:
        if (ink.r <= ink.b || ink.r <= 1.5f*ink.g)
            return old.r <= old.b || old.r <= 1.5f*old.g ? old : (Color){68,119,204,255};
        break;
    case NET_STORE:
        if (ink.r < 100 || ink.g > 115)
            return old.r < 100 || old.g > 115 ? old : (Color){255,207,72,255};
        break;
    case JELLY_STAND:
        // The cloth keeps its folds and the tube its shading.
        if (!printed(ink) && !printed(old)) return old;
        break;
    case MARKET:
        if (ink.r > 210 && old.r > 210) return old;
        break;
    case BOATING_SCHOOL:
        // Keep the curved green rim where it dips into the first line.
        if (ink.g > ink.r && old.r < 120 && old.g > old.r) return old;
        if (ink.r < 120 && ink.g > ink.r) return (Color){136,204,34,255};
        break;
    default: break;
    }
    return ink;
}

static void restore_label(Image flipped, Image source, Label label)
{
    const Color *pixels = source.data;
    Color *out = flipped.data;
    int w = source.width;
    for (int x = label.left; x <= label.right; x++) {
        int other = label.left + label.right - x;
        if (x >= w || other >= w) continue;
        float dx = (x - other)*.5f;
        float center = label.middle + dx*(label.slope + label.bow*dx);
        int shift = (int)roundf(-2*label.slope*dx);
        for (int y = (int)(center - label.radius); y <= center + label.radius; y++) {
            int sy = y + shift;
            if (y < 0 || sy < 0 || y >= source.height || sy >= source.height) continue;
            Color *dst = &out[y*w + w-1-x];
            Color ink = pixels[sy*w + other];
            if (label.kind == KELPSHAKE) {
                // Carry only the red paint around the neck. The foil's
                // horizontal shading runs through the clear strip above it.
                Color foil = pixels[374*w+x], backing = pixels[374*w+other];
                float coverage = (backing.g-ink.g)/fmaxf(1,backing.g-36);
                ink = ColorLerp(foil,(Color){167,36,32,255},fmaxf(0,fminf(1,coverage)));
            }
            // Tomato overlaps the top corner of the second line.
            if (label.kind == SEED_SHOP) {
                if (x >= 510 && y < 206) continue;
                if (other >= 510 && sy < 206) ink = (Color){238,255,187,255};
            }
            // The museum board has a vertical shadow across all three lines.
            if (label.kind == MUSEUM && ink.g >= 153 && ink.b < 80 && ink.r >= 170)
                ink = x < 582 ? (Color){187,170,34,255} : (Color){204,204,51,255};
            if (label.kind == SALTY_SPITOON) {
                // Its lines interlock. Lift an old stroke along with the pale
                // line around it, unless a line above has already been laid
                // over it. The new black lies between the two of the original.
                Color old = pixels[y*w+x], board = *dst;
                bool pale = old.g > 200 && old.b < 20 && brushed(source,x,y,3);
                if ((pale || brushwork(source,x,y) > 0) && dst->r == old.r && dst->g == old.g)
                    board = planks(x,y);
                ink = ColorLerp(board,(Color){8,8,0,255},brushwork(source,other,sy));
            }
            ink = lettering(label.kind, *dst, ink);
            ink.a = dst->a;
            *dst = ink;
        }
    }
}

Image facing_image(int kind, Image source)
{
    Image flipped = {0};
    if (!source.data || source.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 ||
        source.width <= 0 || source.height <= 0) return flipped;

    for (size_t i = 0; i < sizeof labels/sizeof *labels; i++) {
        if (labels[i].kind != kind) continue;
        if (!flipped.data) {
            flipped = ImageCopy(source);
            if (!flipped.data) return (Image){0};
            ImageFlipHorizontal(&flipped);
        }
        restore_label(flipped, source, labels[i]);
    }
    if (kind == ICE_CREAM) swap_boards(flipped, source);
    if (kind == JELLY_STAND) turn_tubes(flipped, source);
    return flipped;
}
