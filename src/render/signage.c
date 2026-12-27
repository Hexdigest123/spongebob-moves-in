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
    {TICKET_BOOTH, 140, 223, 96.6f, 14, -.33f, .0018f},
    {TICKET_BOOTH, 143, 235, 123.1f, 13.4f, -.383f, .0038f},
    {TICKET_BOOTH, 161, 254, 224.2f, 7.4f, -.428f, -.0023f},
    {TICKET_BOOTH, 183, 248, 238.9f, 7.8f, -.516f, -.0043f},
    {LOVE_APPLES, 25, 58, 97.6f, 6.5f, .437f, -.0037f},
    {LOVE_APPLES, 28, 91, 128.2f, 13.6f, .419f, -.0004f},
    {BALLOON_CART, 60, 122, 232, 24, .5f, 0},
    {KISSING_BOOTH, 94, 160, 124.9f, 12.2f, -.393f, -.0006f},
    {TOSS_A_CLAM, 144, 242, 228.2f, 15, -.494f, -.001f},
    {FUN_HOUSE, 218, 297, 344, 32, -.35f, 0},
    {BUDDY_BOUNCE, 206, 279, 173, 29, -.27f, 0},
};

// Too steep to move by columns. Each line is painted square to its own
// direction (dx, dy), so turning it end for end there keeps the letters whole.
typedef struct { int kind; float x, y, dx, dy, length, height; } Steep;
static const Steep steep[] = {
    {SANTA_TRAP, 101, 47.5f, .66f, .751f, 32, 9},
    {SANTA_TRAP, 182, 82, .58f, .815f, 42, 7.5f},
};

static void turn_line(Image flipped, Image source, Steep line)
{
    const Color *pixels = source.data;
    Color *out = flipped.data;
    int w = source.width, reach = (int)(line.length+line.height);
    for (int y = (int)line.y-reach; y <= line.y+reach; ++y) {
        for (int x = (int)line.x-reach; x <= line.x+reach; ++x) {
            float dx = x-line.x, dy = y-line.y;
            float along = dx*line.dx+dy*line.dy;
            if (fabsf(along) > line.length || fabsf(dx*line.dy-dy*line.dx) > line.height) continue;
            int u = (int)roundf(x-2*along*line.dx), v = (int)roundf(y-2*along*line.dy);
            if (x < 0 || y < 0 || u < 0 || v < 0 || x >= w || u >= w ||
                y >= source.height || v >= source.height) continue;
            out[y*w + w-1-x] = pixels[v*w+u];
        }
    }
}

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
    if (carnival_kind(label.kind)) return; // Done by turn_signs().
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
            ink = lettering(label.kind, *dst, ink);
            ink.a = dst->a;
            *dst = ink;
        }
    }
}

/* The carnival's letters share their strips with petals, roofs and grass. There
 * only the ink moves, and by fractions of a pixel, which keeps its edges smooth. */
typedef enum { PLAIN, INK, PROP } Paint;

static Paint paint(int kind, int x, int y, Color c)
{
    const int r = c.r, g = c.g, b = c.b;
    if (c.a < 200) return PROP;
    switch (kind) {
    case TICKET_BOOTH: // The hand's outline, the roof and the awning.
        if (r+7 <= g) return PLAIN;
        return b < 55+.85f*g || (g < 12 && r < 105 && b < r+4) ? PROP : INK;
    case LOVE_APPLES: // The rim, the border, the cloth and the wheels.
        if (r > g+88 && g < 142) return INK;
        return r < g+60 || r < 175 ? PROP : PLAIN;
    case BALLOON_CART:
        if (r > g+45 && r > b+10) return INK;
        return b < 100 ? PROP : PLAIN;
    case KISSING_BOOTH: // The white edge, the curtains and the dark below the board.
        if (r > 150 && g > 40 && g < .72f*r) return INK;
        return b > 60 || g < 41 || r < 151 ? PROP : PLAIN;
    case TOSS_A_CLAM: // The counter's edge and the twigs.
        if (r < 200 && g > r-30 && (b > 24 || g > r)) return INK;
        return g > 180 || r < 200 ? PROP : PLAIN;
    case FUN_HOUSE: // The flowers and the steps, with their outlines.
        if (b > r+6 || b+6 < g || y < 321-.6f*fmaxf(0,x-264) || y > 383+.3f*(x-222)) return PROP;
        return g > 84 || r < 160 ? INK : PLAIN;
    case BUDDY_BOUNCE:
        if (r > g+15) return b+15 > g ? INK : PROP;
        return b < 150 ? PROP : PLAIN;
    default: return PLAIN;
    }
}

static Color wall(Label l)
{
    switch (l.kind) {
    case TICKET_BOOTH: return l.middle < 160 ? (Color){199,209,239,255} : (Color){121,192,242,255};
    case LOVE_APPLES: return (Color){238,153,187,255};
    case BALLOON_CART: return (Color){153,153,221,255};
    case KISSING_BOOTH: return (Color){232,172,5,255};
    case TOSS_A_CLAM: return (Color){242,160,178,255};
    case FUN_HOUSE: return (Color){198,64,99,255};
    case BUDDY_BOUNCE: return (Color){194,216,215,255};
    default: return BLANK;
    }
}

static float line(Label l, int x)
{
    const float dx = x-.5f*(l.left+l.right);
    return l.middle+dx*(l.slope+l.bow*dx);
}

// The strips of two lines may overlap. The ink there belongs to the nearer line.
static bool owns(Label l, int x, int y)
{
    const float away = fabsf(y-line(l,x))/l.radius;
    for (size_t i = 0; i < sizeof labels/sizeof *labels; ++i)
        if (labels[i].kind == l.kind && x >= labels[i].left && x <= labels[i].right &&
            fabsf(y-line(labels[i],x))/labels[i].radius < away) return false;
    return true;
}

static bool inked(Image source, Label l, int x, int y)
{
    return paint(l.kind,x,y,((const Color *)source.data)[y*source.width+x]) == INK && owns(l,x,y);
}

static int ink_around(Image source, Label l, int x, int y)
{
    int n = 0;
    for (int i = 0; i < 9; ++i) n += inked(source,l,x-1+i%3,y-1+i/3);
    return n;
}

// Three in a block of nine make a stroke. Less is dirt.
static Color written(Image source, Label l, int x, int y)
{
    return inked(source,l,x,y) && ink_around(source,l,x,y) > 2 ?
           ((const Color *)source.data)[y*source.width+x] : wall(l);
}

static void move_ink(Image flipped, Image source, Label l, bool erase)
{
    const int w = source.width;
    const Color plain = wall(l), *pixels = source.data;
    for (int x = l.left; x <= l.right; ++x) {
        const int other = l.left+l.right-x, last = (int)floorf(line(l,x)+l.radius)+1;
        for (int y = (int)ceilf(line(l,x)-l.radius)-1; y <= last; ++y) {
            const float from = y-line(l,x)+line(l,other);
            const int top = (int)floorf(from);
            if (x < 1 || other < 1 || x >= w-1 || other >= w-1 || y < 1 || top < 1 ||
                y >= source.height-2 || top >= source.height-2 || paint(l.kind,x,y,pixels[y*w+x]) == PROP) continue;
            Color ink = plain;
            if (!erase) ink = ColorLerp(written(source,l,other,top),written(source,l,other,top+1),from-top);
            else if (!ink_around(source,l,x,y)) continue;
            if (!erase && ColorIsEqual(ink,plain)) continue;
            Color *dst = &((Color *)flipped.data)[y*w+w-1-x];
            ink.a = dst->a;
            *dst = ink;
        }
    }
}

static void turn_signs(Image flipped, Image source, int kind)
{
    for (int erase = 1; erase >= 0; --erase)
        for (size_t i = 0; i < sizeof labels/sizeof *labels; ++i)
            // The wheel hides half of the balloon cart's word. Its other side is plain.
            if (labels[i].kind == kind && (erase || kind != BALLOON_CART))
                move_ink(flipped,source,labels[i],erase);
}

Image facing_image(int kind, Image source)
{
    Image flipped = {0};
    if (!source.data || source.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 ||
        source.width <= 0 || source.height <= 0) return flipped;

    enum { LABELS = sizeof labels/sizeof *labels, LINES = LABELS+sizeof steep/sizeof *steep };
    for (int i = 0; i < LINES; i++) {
        if ((i < LABELS ? labels[i].kind : steep[i-LABELS].kind) != kind) continue;
        if (!flipped.data) {
            flipped = ImageCopy(source);
            if (!flipped.data) return (Image){0};
            ImageFlipHorizontal(&flipped);
        }
        if (i < LABELS) restore_label(flipped, source, labels[i]);
        else turn_line(flipped, source, steep[i-LABELS]);
    }
    if (kind == ICE_CREAM) swap_boards(flipped, source);
    if (flipped.data && carnival_kind(kind)) turn_signs(flipped, source, kind);
    return flipped;
}
