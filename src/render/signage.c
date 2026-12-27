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
    // The Games. All but the dojo and the shop are sheets of parts, with the front laid out as it stands.
    {KARATE_DOJO, 56, 75, 529, 61, -.46f, 0},
    {COLISEUM, 90, 150, 278, 8, .22f, -.0094f},
    {SPIN_CLASS, 224, 277, 389, 15, .44f, -.0117f},
    {SPIN_CLASS, 218, 286, 420.5f, 15, .434f, -.0097f},
    {SPIN_CLASS, 62, 264, 213, 32, -.2f, 0},
    {DANCE_STUDIO, 343, 490, 281.5f, 22, -.488f, 0},
    {DANCE_STUDIO, 246, 328, 206, 35, -.2f, 0},
    {DANCE_STUDIO, 333, 376, 180, 34, -.2f, 0},
    {DANCE_STUDIO, 384, 440, 144, 34, -.2f, 0},
    {FULL_OF_HEALTH, 238, 460, 329.7f, 21, -.488f, .00296f},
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

// The inside of the tin is yellow with olive letters. The fish on it, the rim and the
// rolled lid are redder or bluer.
static bool tin_label(Color c) { return c.g > .6f*c.r && c.b <= .5f*c.r; }

// The letters end above the fish, and before half an E that the roll covers.
static bool tin_letters(int x, int y)
{
    return x < 247-.35f*(y-200) && (x < 140 || y < fmaxf(221,232-.355f*(x-150)));
}

// The wall behind the neon notes, between its bright edge, the cap of a pillar and the awning.
static bool dance_wall(int x, int y)
{
    return y > 305.5f-.489f*x && y < 391.5f-.497f*x && (x > 265 || y > (x > 249 ? 300.5f-.42f*x : 211));
}

static Color games_label(Label label, Color old, Color ink, Vector2 here, Vector2 there)
{
    if (label.kind == COLISEUM) {
        // A bright stripe runs down the green cup.
        const Color cup[] = {{34,187,68,255},{68,255,136,255}}, letters[] = {{34,51,34,255},{85,119,85,255}};
        const int to = here.x > 145, from = there.x > 145;
        float coverage = (float)(cup[from].g-ink.g)/(cup[from].g-letters[from].g);
        return ColorLerp(cup[to],letters[to],fmaxf(0,fminf(1,coverage)));
    }
    if (label.kind == SPIN_CLASS && label.slope < 0) {
        if (!tin_label(old)) return old;
        // The light band along the top has a little more blue than the rest.
        if (!tin_letters(there.x,there.y) || !tin_label(ink) || ink.r > 225)
            return old.r > 225 && old.b > 17 ? old : (Color){238,238,17,255};
    }
    if (label.kind == FULL_OF_HEALTH) {
        // Red letters in an arch on plain paper. The sun below them keeps its rays.
        const Color paper = {205,181,97,255}, red = {194,52,40,255};
        if (old.b > paper.b+8) return old;
        return ColorLerp(paper,red,fmaxf(0,fminf(1,(float)(paper.g-ink.g)/(paper.g-red.g))));
    }
    if (label.kind == DANCE_STUDIO && label.slope > -.4f) {
        if (!dance_wall(here.x,here.y)) return old;
        if (!dance_wall(there.x,there.y)) return (Color){119,85,102,255};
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
            ink = lettering(label.kind, *dst, ink);
            ink = games_label(label, *dst, ink, (Vector2){x,y}, (Vector2){other,sy});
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
    return flipped;
}
