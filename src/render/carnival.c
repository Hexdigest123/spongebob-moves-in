/* The Glove World carnival (HEX-307): the stalls and rides that go with the wheel
 * and the coaster. Every piece is an ordinary lot of the town.
 *
 * Most of them are the supplied pictures. Five are supplied models that keep
 * moving. Each of those is drawn into a sheet of its own, with its own depth, and
 * the sheet takes the place of the picture in Art. So whatever draws, outlines or
 * lists a lot follows the movement by itself. */
#include "render/carnival.h"
#include "render/lighting.h"
#include "core/patchy_town.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>

enum { SS = 3 }; // Sheet pixels per pixel at 100% zoom.

// Width and foot of each sheet are in the catalog, so a sheet stands like any
// picture. It leaves at least 2 px clear around everything that moves.
static const struct {
    int kind;
    const char *name;
    float scale;  // Pixels per unit of the model, which is one cell.
    int height;   // Of the sheet, at 100% zoom.
    Vector2 foot; // The model's point over the middle of the lot.
} models[LIVE_LOTS] = {
    {THE_MITTEN,"the-mitten",86,190,{.12f,.45f}},
    {SAUCER_RIDE,"saucer-ride",118,200,{-.005f,.15f}},
    {MERRY_GO_ROUND,"merry-go-round",106,175,{-.03f,.31f}},
    {HEART_A_WHIRL,"heart-a-whirl",78,242,{-.005f,.13f}},
    {HEART_COASTER,"heart-coaster",104,342,{-.03f,.69f}}
};

/* ---- lights ------------------------------------------------------------- */

// Measured in the pixels of the supplied picture or skin: a strip from left to
// right around its middle, which may lean like the wall it is on. With a paint,
// the pixels near that color turn into light; its alpha says how near. Without
// one, all of the strip is lit and fades towards its edges. With a gain, what
// is painted there keeps its own colors, that much brighter and tinted by the
// light. The alpha of the light is its strength. Later rows shine over earlier ones.
typedef struct {
    int kind;
    float left, right, middle, half, lean, gain;
    Color paint, light;
} Shine;

// One of the small hearts where the struts of the Heart-A-Coaster meet.
#define BULB(x,y) {HEART_COASTER, (x)-8,(x)+8, y,7,0, 0, {204,4,4,70},{255,92,84,255}}

static const Shine shines[] = {
    // The hand with the park's name, the two windows, the panes below, the hearts.
    {TICKET_BOOTH, 74,246, 104,104,0, 0, {199,209,239,75},{255,206,240,120}},
    {TICKET_BOOTH, 134,164, 318,19,.42f, 0, {118,212,255,150},{255,214,132,232}},
    {TICKET_BOOTH, 165,293, 294,21,-.46f, 0, {165,241,255,130},{255,220,140,238}},
    {TICKET_BOOTH, 143,290, 336,30,-.40f, 0, {118,220,240,80},{255,206,120,215}},
    {TICKET_BOOTH, 139,239, 116,38,0, 0, {158,12,128,80},{255,96,220,240}},
    {TICKET_BOOTH, 99,132, 236,24,0, 0, {238,170,20,95},{255,208,84,240}},
    {TICKET_BOOTH, 264,295, 170,30,0, 0, {238,170,20,95},{255,208,84,240}},
    // Only the lettering on the two carts, and the big apple.
    {LOVE_APPLES, 24,60, 98,8,.44f, 0, {164,44,76,75},{255,112,104,240}},
    {LOVE_APPLES, 24,60, 97,15,.35f, 0, {208,36,36,80},{255,90,80,210}},
    {LOVE_APPLES, 28,94, 127,15,.45f, 0, {200,32,112,80},{255,96,176,220}},
    {LOVE_APPLES, 108,149, 131,22,0, 0, {255,68,51,60},{255,100,70,170}},
    {BALLOON_CART, 62,121, 231,15,.55f, 0, {246,92,20,80},{255,160,60,215}},
    // The cloth lets a little light through, the way in much more.
    {CARNIVAL_TENT_1, 20,230, 288,86,0, 2, {0},{255,214,160,110}},
    {CARNIVAL_TENT_1, 50,205, 140,45,0, 0, {245,60,54,70},{255,92,80,170}},
    {CARNIVAL_TENT_1, 158,203, 322,44,0, 0, {84,76,60,50},{255,200,104,240}},
    {CARNIVAL_TENT_2, 20,230, 288,86,0, 2, {0},{255,214,160,110}},
    {CARNIVAL_TENT_2, 28,218, 236,26,0, 0, {252,216,66,80},{255,226,110,235}},
    {CARNIVAL_TENT_2, 158,203, 322,44,0, 0, {84,76,60,50},{255,200,104,240}},
    {CARNIVAL_TENT_3, 20,230, 288,86,0, 2, {0},{255,214,190,110}},
    {CARNIVAL_TENT_3, 34,220, 270,72,0, 0, {245,50,64,90},{255,84,96,200}},
    {CARNIVAL_TENT_3, 161,204, 322,44,0, 0, {84,76,60,50},{255,200,104,240}},
    {KISSING_BOOTH, 100,148, 174,40,-.5f, 2.4f, {112,81,59,60},{255,214,150,240}},
    {KISSING_BOOTH, 100,148, 178,42,-.5f, 1.3f, {150,180,216,80},{255,236,200,235}},
    {KISSING_BOOTH, 90,174, 122,26,-.5f, 0, {232,172,5,60},{255,196,60,120}},
    {KISSING_BOOTH, 94,161, 126,27,-.45f, 0, {246,90,66,90},{255,104,92,250}},
    {KISSING_BOOTH, 17,54, 145,19,0, 0, {232,172,5,70},{255,206,74,245}},
    {KISSING_BOOTH, 82,124, 65,15,-.2f, 0, {238,72,70,100},{255,104,108,200}},
    {TOSS_A_CLAM, 128,254, 173,38,-.46f, 2.1f, {0},{255,222,180,245}},
    {TOSS_A_CLAM, 145,243, 229,34,-.42f, 0, {2,206,88,80},{120,255,160,250}},
    {TOSS_A_CLAM, 49,81, 102,17,0, 0, {229,143,162,50},{255,160,190,200}},
    {TOSS_A_CLAM, 16,116, 186,78,0, 0, {246,92,141,45},{255,110,165,210}},
    // The sign, both eyes, the flowers as a string of bulbs, the hearts in the door.
    {FUN_HOUSE, 203,310, 341,54,0, 0, {198,64,99,60},{255,80,130,150}},
    {FUN_HOUSE, 214,302, 346,27,-.28f, 0, {255,214,228,115},{255,232,216,250}},
    {FUN_HOUSE, 206,284, 191,32,-.25f, 0, {64,120,188,75},{84,186,255,200}},
    {FUN_HOUSE, 206,284, 191,32,-.25f, 0, {255,255,255,110},{255,248,222,240}},
    {FUN_HOUSE, 302,364, 161,28,-.2f, 0, {64,120,188,75},{84,186,255,200}},
    {FUN_HOUSE, 302,364, 161,28,-.2f, 0, {255,255,255,110},{255,248,222,240}},
    {FUN_HOUSE, 76,306, 283,26,0, 0, {225,180,70,110},{255,222,120,250}},
    {FUN_HOUSE, 223,238, 426,9,0, 2, {0},{255,196,120,240}},
    {FUN_HOUSE, 246,260, 419,9,0, 2, {0},{255,196,120,240}},
    {BUDDY_BOUNCE, 60,148, 257,37,.4f, 2, {86,74,90,50},{255,200,160,200}},
    {BUDDY_BOUNCE, 200,272, 254,40,0, 2, {86,74,90,50},{255,200,160,200}},
    {BUDDY_BOUNCE, 180,292, 166,50,0, 0, {196,220,215,60},{214,250,255,140}},
    {BUDDY_BOUNCE, 205,283, 172,38,-.2f, 0, {220,58,74,80},{255,84,104,250}},
    {BUDDY_BOUNCE, 163,198, 295,17,0, 0, {204,38,54,60},{255,84,100,240}},
    {BUDDY_BOUNCE, 279,308, 250,16,0, 0, {204,38,54,60},{255,84,100,240}},
    // The rainbow band by band, its name, the balloons, the signal at the crossing.
    {THE_MITTEN, 22,104, 195,60,0, 0, {236,20,36,70},{255,70,90,110}},
    {THE_MITTEN, 266,362, 100,56,0, 0, {236,20,36,70},{255,70,90,110}},
    {THE_MITTEN, 104,302, 210,84,0, 0, {236,36,20,60},{255,72,56,190}},
    {THE_MITTEN, 88,104, 262,34,0, 0, {236,36,20,60},{255,72,56,190}},
    {THE_MITTEN, 88,302, 210,84,0, 0, {252,116,36,50},{255,146,60,190}},
    {THE_MITTEN, 88,302, 210,84,0, 0, {252,252,52,70},{255,250,110,190}},
    {THE_MITTEN, 88,302, 210,84,0, 0, {84,204,52,70},{120,255,100,190}},
    {THE_MITTEN, 88,302, 210,84,0, 0, {84,172,252,60},{110,200,255,190}},
    {THE_MITTEN, 88,302, 210,84,0, 0, {52,84,204,60},{84,120,255,190}},
    {THE_MITTEN, 142,282, 180,38,0, 0, {252,188,244,50},{255,200,250,255}},
    {THE_MITTEN, 420,447, 229,12,0, 0, {236,20,36,70},{255,60,56,250}},
    {SAUCER_RIDE, 226,328, 145,22,-.56f, 0, {140,206,238,50},{190,248,255,255}},
    {SAUCER_RIDE, 8,49, 133,20,0, 0, {200,46,46,60},{255,84,70,250}},
    // The hem in its three shades and the deck are lit from below the roof, the
    // stars and posts by themselves.
    {MERRY_GO_ROUND, 28,330, 214,62,0, 1.5f, {238,153,204,36},{255,214,226,170}},
    {MERRY_GO_ROUND, 28,330, 214,62,0, 1.5f, {221,141,187,20},{255,214,226,150}},
    {MERRY_GO_ROUND, 28,330, 214,62,0, 1.5f, {204,102,170,24},{255,214,226,110}},
    {MERRY_GO_ROUND, 46,320, 366,64,0, 0, {136,153,187,50},{255,214,160,140}},
    {MERRY_GO_ROUND, 34,332, 442,64,0, 0, {250,168,66,50},{255,190,90,130}},
    {MERRY_GO_ROUND, 42,324, 447,50,0, 0, {252,252,40,90},{255,246,120,255}},
    // The big heart, the red marks on the ring, the trim of the seats.
    {HEART_A_WHIRL, 2,180, 86,84,0, 2, {0},{255,200,190,230}},
    {HEART_A_WHIRL, 192,398, 102,60,0, 0, {120,14,10,70},{255,96,70,255}},
    {HEART_A_WHIRL, 24,436, 397,90,0, 0, {216,66,232,60},{255,130,250,240}},
    // The panes, the porthole, and the shell lamp with the cone painted below it.
    {FUN_FACTORY, 116,238, 397,46,.5f, 0, {153,255,255,110},{255,214,132,240}},
    {FUN_FACTORY, 299,317, 421,17,0, 0, {153,255,255,110},{255,214,132,240}},
    {FUN_FACTORY, 84,108, 545,17,0, 0, {221,255,255,110},{255,220,140,240}},
    {FUN_FACTORY, 421,498, 536,67,0, 0, {230,238,153,64},{255,240,150,235}},
    {FUN_FACTORY, 444,473, 471,7,0, 0, {255,255,238,70},{255,252,224,255}},
    // The big heart with its box, the hearts on the two posts, the bulbs, the car.
    {HEART_COASTER, 145,325, 107,75,0, 0, {170,17,0,50},{200,40,30,70}},
    {HEART_COASTER, 145,325, 107,75,0, 0, {238,102,68,50},{255,110,80,110}},
    {HEART_COASTER, 145,325, 107,75,0, 0, {238,34,0,60},{255,70,50,170}},
    {HEART_COASTER, 145,325, 107,75,0, 0, {255,204,221,90},{255,190,196,210}},
    {HEART_COASTER, 145,325, 107,75,0, 0, {255,176,119,60},{255,222,168,255}},
    {HEART_COASTER, 145,325, 107,75,0, 0, {255,85,136,70},{255,120,176,245}},
    {HEART_COASTER, 25,68, 53,22,-.6f, 0, {170,17,0,50},{210,44,32,170}},
    {HEART_COASTER, 25,68, 53,22,-.6f, 0, {238,34,0,70},{255,84,64,230}},
    {HEART_COASTER, 34,65, 44,8,-.45f, 0, {238,102,68,60},{255,140,112,240}},
    {HEART_COASTER, 52,64, 40,6,0, 0, {255,204,221,160},{255,226,216,250}},
    {HEART_COASTER, 427,485, 240,28,0, 0, {170,17,0,50},{210,44,32,170}},
    {HEART_COASTER, 427,485, 243,29,0, 0, {238,34,0,70},{255,84,64,230}},
    {HEART_COASTER, 436,482, 230,18,0, 0, {238,102,68,60},{255,140,112,240}},
    {HEART_COASTER, 436,482, 230,18,0, 0, {255,204,221,160},{255,226,216,250}},
    BULB(95,289), BULB(116,350), BULB(152,421), BULB(181,313), BULB(263,308), BULB(310,259),
    BULB(357,213), BULB(359,319), BULB(354,359), BULB(318,425), BULB(234,439),
    {HEART_COASTER, 384,512, 48,47,0, 0, {252,4,84,80},{255,90,150,240}},
};

static float ease(float t)
{
    t = fmaxf(0,fminf(1,t));
    return t*t*(3-2*t);
}

static Color shining(const Shine *s, Color c, float x, float y)
{
    const float wide = .5f*(s->right-s->left), u = (x-s->left-wide)/wide;
    const float v = (y-s->middle-s->lean*u*wide)/s->half;
    if (!c.a || fabsf(u) > 1 || fabsf(v) > 1) return BLANK;
    Color light = s->light;
    float power;
    if (s->paint.a) {
        const float r = c.r-s->paint.r, g = c.g-s->paint.g, b = c.b-s->paint.b;
        power = 1.8f*(1-sqrtf(r*r+g*g+b*b)/s->paint.a);
    } else power = 8*(1-fmaxf(fabsf(u),fabsf(v)));
    if (s->gain) {
        light.r = (unsigned char)(light.r*fminf(1,s->gain*c.r/255));
        light.g = (unsigned char)(light.g*fminf(1,s->gain*c.g/255));
        light.b = (unsigned char)(light.b*fminf(1,s->gain*c.b/255));
    }
    light.a = (unsigned char)(s->light.a*ease(power)*c.a/255);
    return light;
}

Image carnival_lights(int kind, Image picture, bool mirrored)
{
    Image image = {0};
    if (!picture.data || picture.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) return image;
    const int w = picture.width, h = picture.height;
    for (size_t i = 0; i < sizeof shines/sizeof *shines; ++i) {
        const Shine *s = &shines[i];
        if (s->kind != kind) continue;
        if (!image.data) image = GenImageColor(w,h,BLANK);
        if (!image.data) return image;
        const Color *from = picture.data;
        Color *to = image.data;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const int at = y*w+(mirrored ? w-1-x : x);
                const Color light = shining(s,from[at],x+.5f,y+.5f);
                if (!light.a) continue;
                // Over what already shines here, neither of them premultiplied.
                const float a = light.a/255.f, below = to[at].a/255.f*(1-a), all = a+below;
                to[at] = (Color){(unsigned char)((light.r*a+to[at].r*below)/all),
                                 (unsigned char)((light.g*a+to[at].g*below)/all),
                                 (unsigned char)((light.b*a+to[at].b*below)/all),
                                 (unsigned char)(255*all+.5f)};
            }
    }
    return image;
}

// Up to 128 it is the skin's own alpha, above that the strength of the light.
void carnival_lamps(Image lights, Image skin)
{
    Color *light = lights.data;
    const Color *c = skin.data;
    for (int i = 0; i < lights.width*lights.height; ++i)
        light[i].a = (unsigned char)(c[i].a < 128 ? c[i].a : 128+light[i].a/2);
}

Color carnival_glow(int kind)
{
    switch (kind) {
    case TICKET_BOOTH: return (Color){255,190,140,255};
    case LOVE_APPLES: return (Color){255,110,170,90};
    case BALLOON_CART: return (Color){255,160,90,90};
    case CARNIVAL_TENT_1: return (Color){255,196,120,200};
    case CARNIVAL_TENT_2: return (Color){255,170,90,200};
    case CARNIVAL_TENT_3: return (Color){255,176,170,200};
    case KISSING_BOOTH: return (Color){255,170,120,220};
    case TOSS_A_CLAM: return (Color){255,190,170,235};
    case FUN_HOUSE: return (Color){255,140,170,230};
    case BUDDY_BOUNCE: return (Color){255,170,170,200};
    case THE_MITTEN: return (Color){255,190,220,230};
    case SAUCER_RIDE: return (Color){150,210,255,180};
    case MERRY_GO_ROUND: return (Color){255,214,140,235};
    case HEART_A_WHIRL: return (Color){255,96,90,230};
    case FUN_FACTORY: return (Color){255,214,130,230};
    case HEART_COASTER: return (Color){255,100,110,230};
    default: return BLANK; // Glovey has no light of his own.
    }
}

void draw_carnival_lights(const Art *art, int kind, int facing, Rectangle box, float power)
{
    const bool turned = (facing & 1) && art->glass_reverse[kind].id;
    const Texture2D light = turned ? art->glass_reverse[kind] : art->glass[kind];
    if (!light.id) return;
    const Rectangle src = {0,0,(facing & 1) && !turned ? -light.width : light.width,light.height};
    if (carnival_live(kind)) BeginShaderMode(art->cast->resolve);
    DrawTexturePro(light,src,box,(Vector2){0},0,Fade(WHITE,power));
    if (carnival_live(kind)) EndShaderMode();
}

/* ---- shadows -------------------------------------------------------------- */

static void corner(float x, float y, Vector2 at)
{
    rlTexCoord2f(x/512,y/512);
    rlVertex2f(at.x,at.y);
}

// The Mitten's rainbow stands along the back of its lot, not over the middle,
// and nothing else on it rises. So the drawing on the skin falls from its own
// foot line, in pixels of the skin and at 100% zoom from the middle of the lot.
static void rainbow_shadow(Texture2D skin, CastShadow s, float zoom, Color shade)
{
    static const Vector2 at[4] = {{0,45},{0,398},{372,212},{372,45}};
    const float scale = .3592f*zoom, reach = scale*s.length/s.height;
    // Falling to the front turns the drawing over. Keep its corners in the usual order.
    const bool over = s.direction.x+s.direction.y > 0;
    rlSetTexture(skin.id);
    rlBegin(RL_QUADS);
    rlColor4ub(shade.r,shade.g,shade.b,shade.a);
    for (int i = 0; i < 4; ++i) {
        const Vector2 p = at[over ? 3-i : i];
        const float ground = 398-.5f*p.x, tall = reach*(ground-p.y);
        const Vector2 foot = {s.foot.x+scale*(p.x-319.4f),s.foot.y+scale*(ground-380.4f)};
        corner(p.x,p.y,(Vector2){foot.x+tall*s.direction.x,foot.y+.5f*tall*s.direction.y});
    }
    rlEnd();
    rlSetTexture(0);
}

// Like the shadow of any building, but of the present pose.
void draw_carnival_shadow(const Art *art, CastShadow s, Color shade)
{
    const Definition d = catalog[s.kind];
    const Texture2D sheet = art->objects[s.kind];
    BeginShaderMode(art->cast->ride_shadow);
    if (s.kind == THE_MITTEN) {
        const float zoom = s.height*sheet.width/(d.anchor*sheet.height*d.width);
        rainbow_shadow(carnival_lot(art->cast,s.kind)->skin,s,zoom,shade);
    } else {
        rlPushMatrix();
        rlTranslatef(s.foot.x,s.foot.y,0);
        rlScalef(1,.5f,1);
        DrawTexturePro(sheet,(Rectangle){0,0,(s.facing & 1) ? -sheet.width : sheet.width,sheet.height},
                       (Rectangle){0,0,s.width,s.length/d.anchor},
                       (Vector2){s.width*foot_across(s.kind,s.facing),s.length},
                       atan2f(s.direction.x,-s.direction.y)*RAD2DEG,shade);
        rlPopMatrix();
    }
    EndShaderMode();
}

/* ---- the models ----------------------------------------------------------- */

// A part without light still hides the lights behind it.
static const char *const lamps =
    "#version 330\n"
    "in vec2 fragTexCoord;\n"
    "uniform sampler2D texture0; out vec4 finalColor;\n"
    "void main(){ vec4 c=texture(texture0,fragTexCoord); if(c.a < .36) discard;"
    "float s=max(0,2*c.a-1); finalColor=vec4(c.rgb*s,s); }\n";

LiveLot *carnival_lot(Cast *cast, int kind)
{
    for (int i = 0; i < LIVE_LOTS; ++i)
        if (models[i].kind == kind) return &cast->live[i];
    return NULL;
}

static Vector2 origin(int i)
{
    const Definition d = catalog[models[i].kind];
    return (Vector2){SS*(d.width*foot_across(models[i].kind,0)-models[i].scale*models[i].foot.x),
                     SS*(models[i].height*d.anchor+models[i].scale*models[i].foot.y)};
}

static void pose(const Cast *cast, int i, float frame, bool night)
{
    const LiveLot *lot = &cast->live[i];
    Texture2D sheet = lot->sheet.texture, glow = lot->glow.texture;
    pose_upright(&lot->model,frame,1,lot->skin,cast->ride_cutout,lot->sheet,origin(i),SS*models[i].scale);
    GenTextureMipmaps(&sheet);
    if (!night) return;
    rlDrawRenderBatchActive();
    rlDisableColorBlend();
    pose_upright(&lot->model,frame,1,lot->lamps,cast->lamps,lot->glow,origin(i),SS*models[i].scale);
    rlEnableColorBlend();
    GenTextureMipmaps(&glow);
}

static bool open_sheet(RenderTexture2D *sheet, int width, int height)
{
    *sheet = LoadRenderTexture(SS*width,SS*height);
    if (!IsRenderTextureValid(*sheet)) return false;
    GenTextureMipmaps(&sheet->texture);
    SetTextureFilter(sheet->texture,TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(sheet->texture,TEXTURE_WRAP_CLAMP);
    // The resolve shader averages four samples, so each may be a level sharper.
    rlTextureParameters(sheet->texture.id,RL_TEXTURE_MIPMAP_BIAS_RATIO,-100);
    return true;
}

// A click counts wherever some part passes during the loop, and in the gaps
// between the parts. Whatever the clear rim can't reach is inside.
static bool fill_gaps(Image *mask)
{
    const int w = mask->width, h = mask->height;
    Color *p = mask->data;
    int *queue = malloc((size_t)w*h*sizeof *queue);
    unsigned char *open = calloc((size_t)w*h,1);
    int head = 0, tail = 0;
    if (queue && open) open[0] = 1, queue[tail++] = 0;
    while (head < tail) {
        const int at = queue[head++], x = at%w, y = at/w;
        const int next[4] = {x ? at-1 : at,x < w-1 ? at+1 : at,y ? at-w : at,y < h-1 ? at+w : at};
        for (int i = 0; i < 4; ++i)
            if (!open[next[i]] && p[next[i]].a < 48) open[next[i]] = 1, queue[tail++] = next[i];
    }
    for (int i = 0; tail && i < w*h; ++i) p[i].a = open[i] ? 0 : 255;
    free(queue);
    free(open);
    return tail > 0;
}

static bool click_mask(const Cast *cast, int i, Image *mask)
{
    const LiveLot *lot = &cast->live[i];
    pose_upright(&lot->model,0,2*lot->model.clips[0].count,lot->skin,cast->ride_cutout,lot->sheet,origin(i),
                 SS*models[i].scale);
    *mask = LoadImageFromTexture(lot->sheet.texture);
    if (!mask->data) return false;
    ImageFormat(mask,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    ImageResizeNN(mask,mask->width/SS,mask->height/SS);
    return mask->data && fill_gaps(mask);
}

bool carnival_init(Art *art)
{
    Cast *cast = art->cast;
    cast->lamps = LoadShaderFromMemory(NULL,lamps);
    if (!IsShaderValid(cast->lamps)) return false;
    for (int i = 0; i < LIVE_LOTS; ++i) {
        const int kind = models[i].kind, width = (int)catalog[kind].width;
        LiveLot *lot = &cast->live[i];
        char path[1024];
        snprintf(path,sizeof path,"%sassets/desktop/rigs/%s.rig",GetApplicationDirectory(),models[i].name);
        if (!rig_load(&lot->model,path)) {
            TraceLog(LOG_WARNING,"Missing or invalid carnival model: %s",path);
            return false;
        }
        if (!lot->skin.id || !lot->lamps.id || !open_sheet(&lot->sheet,width,models[i].height) ||
            !open_sheet(&lot->glow,width,models[i].height) || !click_mask(cast,i,&art->masks[kind])) return false;
        pose(cast,i,0,true); // For the menus, until one stands in town.
        art->objects[kind] = lot->sheet.texture;
        art->glass[kind] = lot->glow.texture;
    }
    return true;
}

void carnival_free(Art *art)
{
    if (!art->cast) return;
    for (int i = 0; i < LIVE_LOTS; ++i) {
        LiveLot *lot = &art->cast->live[i];
        art->objects[models[i].kind] = art->glass[models[i].kind] = (Texture2D){0}; // Only borrowed.
        rig_free(&lot->model);
        if (lot->alpha.data) UnloadImage(lot->alpha);
        if (lot->skin.id) UnloadTexture(lot->skin);
        if (lot->lamps.id) UnloadTexture(lot->lamps);
        if (lot->sheet.id) UnloadRenderTexture(lot->sheet);
        if (lot->glow.id) UnloadRenderTexture(lot->glow);
        *lot = (LiveLot){0};
    }
    if (art->cast->lamps.id) UnloadShader(art->cast->lamps);
    art->cast->lamps = (Shader){0};
}

// A ride out of view can still throw its shadow into it.
static bool near_view(const Game *g, const Art *art, Object o, int facing)
{
    const Rectangle b = object_box(g,art,o,facing);
    const float reach = b.width+b.height;
    return CheckCollisionRecs((Rectangle){b.x-reach,b.y-reach,b.width+2*reach,b.height+2*reach},view_bounds());
}

static float ride_time(const Game *g, const LiveLot *lot)
{
    return (float)(g->clock.ticks%lot->model.clips[0].count+g->clock.remainder);
}

// Patchy's labels follow the current pose, even when the pointer is over
// something inside the sweep of a chair. The art test's full-loop mask stays intact.
bool carnival_hit(const Game *g, const Art *art, int kind, int facing, Rectangle box, Vector2 point)
{
    if (!art->cast || !CheckCollisionPointRec(point,box)) return false;
    const LiveLot *lot = carnival_lot(art->cast,kind);
    if (!lot || !lot->alpha.data) return false;
    int i = (int)(lot-art->cast->live);
    Vector2 o = origin(i);
    float x = (point.x-box.x)/box.width, y = (point.y-box.y)/box.height;
    float scale = SS*models[i].scale;
    Vector2 local = {(((facing & 1) ? 1-x : x)*lot->sheet.texture.width-o.x)/scale,
                     (o.y-y*lot->sheet.texture.height)/scale};
    return pose_hit(&lot->model,ride_time(g,lot),lot->alpha,local);
}

void pose_carnival(const Game *g, const Art *art)
{
    const bool night = night_amount(g->sky_ticks) > .08f;
    for (int i = 0; i < LIVE_LOTS; ++i) {
        const int kind = models[i].kind;
        bool seen = g->tool == PLACE && g->preview.kind == kind;
        for (int j = 0; g->elsewhere && j < g->elsewhere->thing_count && !seen; ++j) {
            const PatchyThing *t = &g->elsewhere->things[j];
            seen = t->kind == kind && near_view(g,art,(Object){kind,t->x,t->y},t->flipped);
        }
        for (int j = 0; j < g->town.count && !seen; ++j)
            seen = g->town.objects[j].kind == kind && near_view(g,art,g->town.objects[j],g->town.flipped[j]);
        if (!seen) continue;
        // The town's clock, as for the wheel: all rides of a kind show the same moment.
        pose(art->cast,i,ride_time(g,&art->cast->live[i]),night);
    }
}
