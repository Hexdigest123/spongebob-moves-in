#include "render/lighting.h"
#include "render/haunts.h"
#include "render/homes.h"
#include "render/party.h"
#include "render/scenery.h"

#include <math.h>
#include <rlgl.h>
#include <stdlib.h>

static int cycle(int ticks)
{
    int t = ticks % SKY_TICKS;
    return t < 0 ? t + SKY_TICKS : t;
}

static float smooth(float value)
{
    float t = fminf(1, fmaxf(0, value));
    return t*t*(3-2*t);
}

// Signed seconds to the nearest sunrise or sunset, positive at night.
// The two spans differ in length, but the fades take the same real time.
static float horizon(int ticks)
{
    int t = cycle(ticks);
    if (t < DAYLIGHT_TICKS) return -fminf(t,DAYLIGHT_TICKS-t)/SIM_HZ;
    return fminf(t-DAYLIGHT_TICKS,SKY_TICKS-t)/SIM_HZ;
}

float night_amount(int sky_ticks)
{
    return smooth(.5f + horizon(sky_ticks)/70);
}

float dusk_amount(int sky_ticks)
{
    return smooth(1 - fabsf(horizon(sky_ticks))/30);
}

static bool morning_sky(int ticks)
{
    int t = cycle(ticks);
    return t < DAYLIGHT_TICKS/2 || t > (DAYLIGHT_TICKS+SKY_TICKS)/2;
}

Color bubble_tint(int sky_ticks)
{
    // Keep a brighter floor than the street so a small meal or coin still
    // reads against a dark roof. Opacity belongs to the individual layer.
    Color tint = ColorLerp(WHITE,(Color){159,179,228,255},night_amount(sky_ticks));
    Color low_sun = morning_sky(sky_ticks) ? (Color){195,231,247,255} : (Color){255,207,169,255};
    return ColorLerp(tint,low_sun,dusk_amount(sky_ticks));
}

static void radial(Vector2 center, float rx, float ry, Color inner, Color outer)
{
    rlPushMatrix();
    rlTranslatef(center.x,center.y,0);
    rlScalef(1,ry/rx,1);
    DrawCircleGradient((Vector2){0},rx,inner,outer);
    rlPopMatrix();
}

// Fading both RGB and alpha to zero gives quadratic additive falloff.
static void glow(Vector2 center, float rx, float ry, Color color, float power)
{
    if (power >= .004f) radial(center,rx,ry,Fade(color,power),BLANK);
}

static void sky(float night, float twilight, bool morning)
{
    Rectangle view = view_bounds();
    // Scale channels separately to preserve the painted linework. The
    // low sun cuts the blue in the evening and the red at daybreak.
    Color top = ColorLerp(WHITE,(Color){66,101,171,255},night);
    Color bottom = ColorLerp(WHITE,(Color){73,78,149,255},night);
    Color high = morning ? (Color){165,226,248,255} : (Color){249,180,136,255};
    Color low = morning ? (Color){157,189,228,255} : (Color){194,131,160,255};
    top = ColorLerp(top,high,twilight);
    bottom = ColorLerp(bottom,low,twilight);
    BeginBlendMode(BLEND_MULTIPLIED);
    DrawRectangleGradientEx(view,top,bottom,bottom,top);
    EndBlendMode();

    BeginBlendMode(BLEND_ADDITIVE);
    Color shallow = Fade((Color){10,35,77,255},night*.64f);
    Color deep = Fade((Color){35,16,80,255},night*.62f);
    DrawRectangleGradientEx(view,shallow,deep,deep,shallow);
    // Keep the low sun and haze on opposite edges at every aspect ratio.
    float sx = view.width/VIEW_W, sy = view.height/VIEW_H;
    float right = view.x+view.width;
    glow((Vector2){view.x+view.width*.37f,view.y-110*sy},920*sx,900*sy,
         (Color){67,167,245,255},night*.16f);
    Color sun = morning ? (Color){164,252,255,255} : (Color){255,155,57,255};
    Color haze = morning ? (Color){93,181,237,255} : (Color){255,69,117,255};
    glow((Vector2){morning ? right : view.x,view.y},1640*sx,1140*sy,sun,twilight*.36f);
    glow((Vector2){morning ? view.x : right,view.y+340*sy},1430*sx,1050*sy,haze,twilight*.22f);
    EndBlendMode();
}

// Centers and radii on a 220 x 220 reference grid over each trimmed frame.
// The two axes scale independently (e.g. the tall, narrow tower portholes).
// A pane with a color is a small light of its own; alpha is its strength.
typedef struct { float x, y, rx, ry; Color color; } Pane;
enum { PANES = 9 };
#define BAUBLE_RED {255,84,66,255}
#define BAUBLE_GREEN {112,255,96,255}
#define BAUBLE_BLUE {84,178,255,255}
#define BAUBLE_GOLD {255,204,72,255}
static const Pane panes[KIND_COUNT][PANES] = {
    [PINEAPPLE]      = {{91,134,13,7}},
    [MOAI]           = {{143,134,7,9},{196,115,7,9}},
    [TREEDOME]       = {{171,180,13,22}},
    [ANCHOR_HOME]    = {{58,202,7,9},{127,135,7,9},{122,181,4,5}},
    [PUFF_HOME]      = {{106,88,5,8}},
    [CONE_HOME]      = {{79,103,10,10},{178,185,10,5}},
    [TOWER_HOME]     = {{123,135,10,2},{135,190,11,2},{191,184,9,2},{165,129,10,2}},
    [KRUSTY_KRAB]    = {{78,156,19,30},{146,153,11,26},{173,127,10,23},{122,159,8,18}},
    [SEED_SHOP]      = {{140,137,10,5}},
    [BAKERY]         = {{100,170,19,12},{147,178,5,6}},
    [CHUM_BUCKET]    = {{146,182,5,4},{169,177,5,4}},
    [FLOWER_SHOP]    = {{38,175,18,19},{113,158,24,10},{179,144,20,19}},
    [PERFUME_SHOP]   = {{113,198,16,10},{196,178,15,10},{106,15,12,8}},
    [JUICE_BAR]      = {{154,168,13,10}},
    [KELPSHAKE]      = {{47,68,13,9},{168,90,13,9},{47,164,13,9},{168,187,15,5}},
    [ICE_CREAM]      = {{50,154,22,18},{104,154,6,6}},
    [MARKET]         = {{153,182,13,14},{192,173,5,9}},
    [BOATING_SCHOOL] = {{116,167,6,8},{186,136,6,8},{151,166,5,5},{52,110,3,3}},
    [LIGHTHOUSE]     = {{115,48,42,10},{51,82,7,4},{165,112,6,4}},
    [HOSPITAL]       = {{34,111,5,5},{158,64,7,7},{82,194,5,6},{109,197,5,6}},
    [POLICE_STATION] = {{47,128,7,10},{105,141,7,10},{171,90,6,6}},
    [GYM]            = {{152,173,7,15},{187,148,5,8},{119,191,5,8}},
    [CINEMA]         = {{175,135,4,18},{174,168,4,10}},
    [JAIL]           = {{93,104,7,5},{147,126,6,5},{180,94,6,5}},
    [MUSEUM]         = {{101,169,6,6},{123,160,6,6}},
    [DAVE_HOME]      = {{75,93,13,6},{85,143,10,5}},
    [JUDY_HOME]      = {{75,93,13,6},{85,143,10,5}},
    [HARRY_HOME]     = {{156,110,11,8},{52,187,10,8},{119,195,6,4}},
    [FRANK_HOME]     = {{43,114,8,8},{115,89,8,8},{91,161,8,8}},
    [MARTHA_HOME]    = {{75,93,13,6},{85,143,10,5}},
    [TOMMY_HOME]     = {{52,89,8,7},{111,90,8,7},{38,153,7,7},{95,190,7,6}},
    [BILL_HOME]      = {{43,114,7,7},{116,90,7,7},{92,162,7,7}}, // Light blue rims glow with wider panes.
    [CIVILIAN_HOME]  = {{54,149.5f,8,7},{167,105.5f,8,11}},
    [CIVILIAN_TOWER] = {{75,93,13,6},{85,143,10,5}},
    [CIVILIAN_BEND]  = {{156,110,11,8},{52,187,10,8},{119,195,6,4}},
    [CIVILIAN_TERRACE] = {{52,89,8,7},{111,90,8,7},{38,153,7,7},{95,190,7,6}},
    [CIVILIAN_PIER] = {{43,114,8,8},{115,89,8,8},{91,161,8,8}},
    // Each area may hold several windows. cast_strength() picks what shines.
    [JENKINS_HOME]   = {{115,173,24.3f,16},{175.7f,172.4f,18.3f,11.9f},{153.7f,88,26.9f,11.5f},{130.2f,125.2f,50.8f,16.7f}},
    [ANGLER_HOME]    = {{188,122,8,9.3f},{116,109,7.6f,9.3f},{166.2f,142.4f,16.7f,7.1f},{136,161.6f,18.1f,13.7f}},
    [SLASHER_HOME]   = {{31.2f,166.5f,10.6f,10.8f},{113,131.4f,7.5f,4.3f},{137.8f,120.2f,6.2f,5},{164.4f,104.2f,8.1f,6.5f}},
    [FORTUNE_TENT]   = {{166.7f,181,13,14.5f},{127,176.2f,25,24.5f},{57.4f,162.6f,33,27.2f}},
    [FORTUNE_TABLE]  = {{118,109.3f,52.6f,41.5f}},
    [CLOCK_TOWER]    = {{76.5f,90.2f,9.8f,3.9f},{128,90,9.8f,3.9f}},
    [NET_STORE]      = {{56,156,6,6},{177,119,6,6}},
    [WORKSHOP]       = {{89,182,6,7}},
    [ROCKET]         = {{62,37,8,4},{27,53,8,6},{99,73,8,5}},
    [STREET_LIGHT]   = {{56,39,44,17}},
    [SUNSET_LIGHT]   = {{56,39,44,17}},
    [TWIN_LIGHT]     = {{25.3f,41.8f,25,17},{194.7f,41.8f,25,17}},
    [LANTERN]        = {{52,142,36,22}},
    [GAS_LAMP]       = {{119,47,51,10}},
    [JACK_LANTERN]   = {{105,124,11,13},{160,109,9,13},{138,166,42,14}},
    [TIKI_TORCH]     = {{35,20,31,20},{183,20,31,20}},
    [DUTCHMAN_STATUE]= {{125,74,10,6},{146,70,7,5}},
    [JUKEBOX]        = {{55,57,38,21},{124,149,10,5},{149,142,10,5},{173,136,10,5}},
    [HOLIDAY_TREE]   = {{115,25,33,19,{255,138,112,235}},
                        {135,60.5f,15,7.7f,BAUBLE_GOLD},{83,75,15,7.7f,BAUBLE_GREEN},
                        {103,86,15,7.7f,BAUBLE_BLUE},{77,112,15,7.7f,BAUBLE_RED},
                        {100,144,15,7.7f,BAUBLE_GOLD},{152,153.5f,15,7.7f,BAUBLE_GREEN},
                        {55,189,15,7.7f,BAUBLE_RED},{198,200.5f,15,7.7f,BAUBLE_RED}},
    [GARLAND_POLE]   = {{163,48,15.5f,7.7f,BAUBLE_BLUE},{195.5f,54.5f,15.5f,7.7f,BAUBLE_GREEN},
                        {127,67,15.5f,7.7f,BAUBLE_RED},{78,86.5f,15.5f,7.7f,BAUBLE_GOLD},
                        {164.5f,164.5f,15.5f,7.7f,BAUBLE_RED}},
    // The gold studs and rims of the harness.
    [LAWN_REINDEER]  = {{42,148,10.5f,13,BAUBLE_GOLD},{51.5f,125.5f,13,11,BAUBLE_GOLD},
                        {70,115.5f,15,9,BAUBLE_GOLD}},
    // The snow under the glass, then the windows of the two houses.
    [SNOW_GLOBE]     = {{110,97,68,65,{206,228,255,120}},{144,92,5.7f,6.3f,{255,226,140,255}},
                        {111,114,3.8f,4.2f,{255,226,140,255}},{123.5f,108,3.8f,4.2f,{255,226,140,255}}},
    // These buildings glow through haunted_mask(). The rows only place the glow.
    [RIB_EYE]        = {{58,154,19,17},{152,159,7,29}},
    [HAUNTED_HOUSE]  = {{159,80,2.4f,5.7f},{84,90,2.8f,7.4f},{160,129,2.4f,5.5f},{75,173,12,5.7f}},
    [SPOOKY_HOUSE]   = {{48,120,6.6f,7.2f},{113,98,6.3f,7.2f},{91,162,5.9f,7.2f},{121,13,5,8}},
    [HAUNTED_FISH_HOUSE] = {{62,186,8.3f,6.8f},{144,116,7.9f,6.6f}},
    [HAUNTED_OUTHOUSE] = {{87,96,7.7f,7}},
    [WITCH_CAULDRON] = {{123,33,68,12}}
};

// Same reference grid as the front. The party uses this same porthole.
static const Pane rear_panes[KIND_COUNT][PANES] = {
    [PINEAPPLE]      = {{91,134,13,7},{61,176,9,6}},
    [MOAI]           = {{107,120,11,10}},
    [TREEDOME]       = {{114,103,105,102}},
    [ANCHOR_HOME]    = {{162,202,7,9},{93,135,7,9},{98,170,5,6}},
    [PUFF_HOME]      = {{114,88,5,8}},
    [CONE_HOME]      = {{79,103,10,10}},
    [TOWER_HOME]     = {{97,135,10,2},{85,190,11,2},{29,184,9,2},{55,129,10,2}},
    [KRUSTY_KRAB]    = {{78,156,19,30},{138,138,4,7},{168,119,4,7}},
    [BAKERY]         = {{100,170,19,12}},
    [FLOWER_SHOP]    = {{38,175,18,19},{113,158,24,10}},
    [JUICE_BAR]      = {{149,158,7,8}},
    [KELPSHAKE]      = {{69,83,14,9},{173,63,12,8},{169,175,12,9}},
    [ICE_CREAM]      = {{50,154,22,18},{111,146,4,6}},
    [MARKET]         = {{29,186,5,7},{52,195,5,7},{75,203,5,7},{108,204,5,7}},
    [BOATING_SCHOOL] = {{116,167,6,8},{186,136,6,8},{52,110,3,3}},
    [LIGHTHOUSE]     = {{105,48,42,10},{169,82,7,4},{55,112,6,4}},
    [HOSPITAL]       = {{34,111,5,5},{158,64,7,7},{82,194,5,6},{109,197,5,6}},
    [POLICE_STATION] = {{47,128,7,10},{105,141,7,10}},
    [GYM]            = {{187,148,5,8},{119,191,5,8}},
    [JAIL]           = {{93,104,7,5},{147,126,6,5},{180,94,6,5}},
    [MUSEUM]         = {{119,169,6,6},{97,160,6,6},{71,155,6,6}},
    [DAVE_HOME]      = {{145,93,13,6},{135,143,10,5}},
    [JUDY_HOME]      = {{145,93,13,6},{135,143,10,5}},
    [HARRY_HOME]     = {{64,110,11,8},{168,187,10,8}},
    [FRANK_HOME]     = {{177,114,8,8},{105,89,8,8},{129,161,8,8}},
    [MARTHA_HOME]    = {{145,93,13,6},{135,143,10,5}},
    [TOMMY_HOME]     = {{168,89,8,7},{109,90,8,7},{182,153,7,7},{100,154,7,7}},
    [BILL_HOME]      = {{177,114,7,7},{104,90,7,7},{128,162,7,7}},
    [JENKINS_HOME]   = {{98.6f,167.2f,39.1f,23.1f},{175.7f,172.4f,18.3f,11.9f},{153.7f,88,26.9f,11.5f},{130.2f,125.2f,50.8f,16.7f}},
    [ANGLER_HOME]    = {{92.4f,114.6f,5.4f,6.8f},{116,109,7.6f,9.3f},{166.2f,142.4f,16.7f,7.1f},{136,161.6f,18.1f,13.7f}},
    [SLASHER_HOME]   = {{113,131.4f,7.5f,4.3f},{137.8f,120.2f,6.2f,5},{164.4f,104.2f,8.1f,6.5f}},
    [FORTUNE_TENT]   = {{151.2f,166.8f,41,28.9f},{57.4f,162.6f,33,27.2f}},
    [CLOCK_TOWER]    = {{76.5f,90.2f,9.8f,3.9f},{128,90,9.8f,3.9f}},
    [CIVILIAN_HOME]  = {{55,115,8,7},{148,143,8,11}},
    [CIVILIAN_TOWER] = {{145,93,13,6},{135,143,10,5}},
    [CIVILIAN_BEND]  = {{64,110,11,8},{168,187,10,8}},
    [CIVILIAN_TERRACE] = {{168,89,8,7},{109,90,8,7},{182,153,7,7},{100,154,7,7}},
    [CIVILIAN_PIER] = {{177,114,8,8},{105,89,8,8},{129,161,8,8}},
    [WORKSHOP]       = {{131,182,6,7},{35,132,4,4}},
    [RIB_EYE]        = {{162,154,19,17}},
    [HAUNTED_HOUSE]  = {{61,80,2.4f,5.7f},{136,90,2.8f,7.4f},{60,129,2.4f,5.5f},{145,173,12,5.7f}},
    [SPOOKY_HOUSE]   = {{172,120,6.6f,7.2f},{107,98,6.3f,7.2f},{129,162,5.9f,7.2f},{99,13,5,8}},
    [HAUNTED_FISH_HOUSE] = {{158,186,8.3f,6.8f},{76,116,7.9f,6.6f}},
    [HAUNTED_OUTHOUSE] = {{133,96,7.7f,7}},
};

static const Pane *windows(int kind, int facing)
{
    return (facing & 2) ? rear_panes[kind] : panes[kind];
}

// The light of the Halloween cast, by name: the shades of other buildings
// follow from their kind number.
static Color cast_color(int kind)
{
    switch (kind) {
    case SLASHER_HOME: return (Color){255,132,46,255};
    case FORTUNE_TENT: return (Color){255,158,74,255};
    case FORTUNE_TABLE: return (Color){92,238,255,255}; // Crystal ball
    case CLOCK_TOWER: return (Color){255,160,48,255};
    default: return (Color){255,200,112,255};
    }
}

// Single pixels of the supplied pictures stray from their surroundings, so
// judge each one together with its neighbors.
static Color mean_color(Image source, int x, int y)
{
    int r = 0, g = 0, b = 0, n = 0;
    for (int j = y ? y-1 : 0; j <= y+1 && j < source.height; ++j)
        for (int i = x ? x-1 : 0; i <= x+1 && i < source.width; ++i, ++n) {
            Color c = GetImageColor(source,i,j);
            r += c.r;
            g += c.g;
            b += c.b;
        }
    return (Color){r/n,g/n,b/n,255};
}

static float cast_strength(int kind, Color c)
{
    switch (kind) {
    case JENKINS_HOME: // The siding is greener than the glass.
        return smooth((c.g-116.f)/72)*smooth((c.b-128.f)/65)*smooth((c.b-c.r-18.f)/68)*smooth((c.b-c.g+20.f)/15);
    case ANGLER_HOME: // Nothing else on his house is blue.
        return smooth((c.b-c.r-20.f)/25)*smooth((c.b-105.f)/30)*(.74f+.26f*smooth((c.g-130.f)/90));
    case SLASHER_HOME: // Openings without glass. The door handles are a colder black.
        return smooth((48.f-c.r)/12)*smooth((26.f-c.g)/8)*smooth((26.f-c.b)/8)*smooth((c.r-c.b-4.f)/8);
    case FORTUNE_TENT: // Purple behind the opening, and a little light through the cloth.
        return smooth((24.f-c.g)/16)*smooth((44.f-abs(c.r-c.b))/16)*(.24f+.7f*smooth((112.f-c.r)/24));
    case FORTUNE_TABLE: // The ball and the flames light up the cloth around them.
        return .5f+.5f*smooth((fmaxf(c.r,fmaxf(c.g,c.b))-226.f)/22);
    default: // Painted orange windows
        return smooth((c.r-180.f)/22)*smooth((c.r-c.b-60.f)/60)*smooth((c.g-90.f)/20);
    }
}

// Use the original illustration as a stencil. Tint only the actual glass,
// keeping crossbars, rivets, door handles and the outlines of the shades.
static Image glass_mask(int kind, Image source, const Pane *row)
{
    if (!source.data || !row[0].rx) return (Image){0};
    bool lamp = light_type(kind) >= 0 || kind == DUTCHMAN_STATUE || kind == JUKEBOX || kind == WITCH_CAULDRON;
    bool cast = halloween_cast_kind(kind);
    Color tint = cast ? ColorLerp(cast_color(kind),(Color){255,239,181,255},.13f) : WHITE;
    Image mask = GenImageColor(source.width,source.height,(Color){tint.r,tint.g,tint.b,0});
    if (!mask.data) return mask;
    Color *pixels = mask.data;
    float sx = 220.f/source.width, sy = 220.f/source.height;
    for (int j = 0; j < PANES && row[j].rx; ++j) {
        Pane p = row[j];
        float rx = p.rx*1.35f, ry = p.ry*1.35f;
        if (kind == JACK_LANTERN) rx *= 1.12f;
        int x0 = (int)fmaxf(0,(p.x-rx)/sx), y0 = (int)fmaxf(0,(p.y-ry)/sy);
        int x1 = (int)fminf(source.width,(p.x+rx)/sx), y1 = (int)fminf(source.height,(p.y+ry)/sy);
        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                Color c = GetImageColor(source,x,y);
                float strength = lamp ? smooth((c.g-126.f)/88)*smooth((c.r-135.f)/78) :
                    smooth((c.g-116.f)/72)*smooth((c.b-128.f)/65)*smooth((c.b-c.r-18.f)/68);
                if (kind == JUKEBOX) strength = smooth((c.r-130.f)/80);
                // The rocket glass is darker than a storefront. Its blue
                // hull and silver rims lack the teal of the three panes.
                if (kind == ROCKET) strength = smooth((c.g-c.r-30.f)/50)*smooth((c.b-115.f)/60);
                if (p.color.a) strength = smooth((fmaxf(c.r,fmaxf(c.g,c.b))-80)/110);
                if (kind == LAWN_REINDEER) strength = smooth((c.g-104.f)/66); // Not the brown coat.
                if (kind == WITCH_CAULDRON) strength = smooth((c.g-c.r-30.f)/40)*smooth((c.g-110.f)/40);
                if (cast) strength = cast_strength(kind,mean_color(source,x,y));
                if (!strength) continue;
                float u = fabsf((x+.5f)*sx-p.x)/rx, v = fabsf((y+.5f)*sy-p.y)/ry;
                bool rounded = !lamp && kind != KRUSTY_KRAB && kind != BAKERY && kind != TREEDOME &&
                               (!cast || kind == FORTUNE_TENT || kind == FORTUNE_TABLE);
                float edge = rounded ? sqrtf(u*u+v*v) : fmaxf(u,v);
                strength *= smooth((1-edge)/(rounded ? .42f : .19f));
                // Light fades toward the tops of the panes, with the warmth
                // strongest near the sill. Keep highlights on shells and flames.
                strength *= lamp ? .74f+c.g*.001f : .84f+.15f*((y+.5f)*sy-p.y)/ry;
                Color *dest = &pixels[y*source.width+x];
                unsigned char alpha = (unsigned char)(c.a*strength);
                if (kind == FORTUNE_TABLE) *dest = (Color){c.r,c.g,c.b,alpha}; // Ball and flames keep their colors.
                if (alpha > dest->a) dest->a = alpha;
            }
        }
    }
    return mask;
}

// Bake a full-color night exposure into the usual glass texture. The rear
// illustration has a swing instead of an airlock and a slightly shifted dome.
static Image treedome_mask(Image source, bool rear)
{
    if (!source.data) return (Image){0};
    Image mask = rear ? GenImageColor(source.width,source.height,BLANK) :
                        glass_mask(TREEDOME,source,panes[TREEDOME]);
    if (!mask.data) return mask;
    Color *pixels = mask.data;
    for (int y = 0; y < source.height; ++y) {
        float v = (y+.5f)*220/source.height;
        for (int x = 0; x < source.width; ++x) {
            Color c = GetImageColor(source,x,y);
            Color *out = &pixels[y*source.width+x];
            float u = (x+.5f)*220/source.width;
            // Retain the small pane stencil and leave the blue steel, bolts,
            // wheel and transparent passage outside the garden light.
            if (!rear && u > 154 && v > 135 && c.b > c.r && c.b >= c.g) {
                *out = (Color){255,220,149,out->a};
                continue;
            }
            if (!c.a) { *out = BLANK; continue; }
            float dx = (u-(rear ? 114 : 106))/106, dy = (v-142)/128;
            float pool = smooth(1-.70f*(dx*dx+dy*dy));
            // Borrow green luminance for amber light on the leaves and lawn.
            // Retain the source values in the shadows instead of filling
            // them with a flat glow. Let more night show through thin glass.
            float a = c.a/255.f;
            float reflection = smooth((c.b-175.f)/60)*smooth((c.g-155.f)/45);
            float red = c.r*.96f+c.g*(.08f+.32f*pool);
            *out = (Color){(unsigned char)fminf(255,red),
                           (unsigned char)(c.g*(.88f+.09f*pool)),
                           (unsigned char)(c.b*.78f),
                           (unsigned char)(c.a*(.46f+.42f*pool)*(1-.65f*a*reflection))};
        }
    }
    return mask;
}

// The haunted buildings are painted with their lights already on: windows,
// candle flames and a green haze. Keep just those, in their own colors.
static Image haunted_mask(int kind, Image source)
{
    if (!source.data) return (Image){0};
    Image mask = GenImageColor(source.width,source.height,BLANK);
    if (!mask.data) return mask;
    Color *pixels = mask.data;
    for (int y = 0; y < source.height; ++y) {
        for (int x = 0; x < source.width; ++x) {
            Color c = GetImageColor(source,x,y);
            float other = fmaxf(c.r,c.b), green = 0, warm = 0;
            // The eaves of the Rib Eye are nearly as warm as a window, and the
            // other two have no green light at all.
            if (kind != HAUNTED_HOUSE && kind != HAUNTED_OUTHOUSE)
                green = smooth((c.g-215.f)/25)*smooth((c.g-other-80)/40);
            if (kind != RIB_EYE)
                warm = smooth((c.r-180.f)/22)*smooth((c.r-c.b-60.f)/60)*smooth((c.g-90.f)/20);
            float strength = fmaxf(warm,green*(c.a < 250 ? .8f : 1));
            c.a = (unsigned char)(c.a*strength);
            pixels[y*source.width+x] = c; // The color stays for the filtering, also where it's clear.
        }
    }
    return mask;
}

Image light_mask(int kind, Image source)
{
    if (kind == SEED_SHOP || kind == NET_STORE) return (Image){0};
    if (kind == TREEDOME) return treedome_mask(source,false);
    if (haunted_building(kind)) return haunted_mask(kind,source);
    return glass_mask(kind,source,panes[kind]);
}

Image rear_light_mask(int kind, Image source)
{
    if (kind == TREEDOME) return treedome_mask(source,true);
    if (haunted_building(kind)) return haunted_mask(kind,source);
    return glass_mask(kind,source,rear_panes[kind]);
}

// One soft, wide kernel for the whole town. Zero slope at the center as
// well as the edge avoids the bright pinprick of a linear radial gradient.
Image spill_gradient(void)
{
    enum { SIDE = 128 };
    Image image = GenImageColor(SIDE,SIDE,BLACK);
    if (!image.data) return image;
    Color *pixels = image.data;
    for (int y = 0; y < SIDE; ++y) {
        for (int x = 0; x < SIDE; ++x) {
            float u = (2*x+1-SIDE)/(float)SIDE, v = (2*y+1-SIDE)/(float)SIDE;
            float t = fmaxf(0,1-u*u-v*v);
            unsigned char w = (unsigned char)(255*t*t*t+.5f);
            pixels[y*SIDE+x] = (Color){w,w,w,w};
        }
    }
    return image;
}

// Screen blending adds proportionally less to already-lit surfaces. That
// keeps overlapping circles of lamplight from bleaching the painted sand.
static void begin_spill(void)
{
    rlSetBlendFactors(RL_ONE_MINUS_DST_COLOR,RL_ONE,RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM);
}

static void spill(const Art *art, Vector2 at, float rx, float ry, Color color, float energy)
{
    Texture2D tex = art->spill;
    if (energy <= .004f || !tex.id) return;
    DrawTexturePro(tex,(Rectangle){0,0,tex.width,tex.height},(Rectangle){at.x-rx,at.y-ry,2*rx,2*ry},
                   (Vector2){0},0,ColorLerp(BLANK,color,energy));
}

// On the ground a little of the blue night tint gives way to the light's
// own color. Use the same falloff for both contributions, including on roads.
static void ground_spill(const Art *art, Vector2 foot, float radius, Color light, float energy)
{
    light.a = 77;
    spill(art,foot,radius,radius*.51f,light,energy);
}

static void pane_tint(const Art *art, int kind, Rectangle box, Color color, float opacity,
                      unsigned visible, int facing)
{
    Texture2D mask = (facing & 2) ? art->rear_glass[kind] : art->glass[kind];
    if (!mask.id) return;
    const Pane *row = windows(kind,facing);
    for (int j = 0; j < PANES && row[j].rx; ++j) {
        if (!(visible & (1u<<j))) continue;
        Pane p = row[j];
        float w = p.rx*2.7f/220, h = p.ry*2.7f/220;
        float x = p.x/220-w*.5f, y = p.y/220-h*.5f;
        Rectangle src = {mask.width*x,mask.height*y,mask.width*w,mask.height*h};
        if (facing & 1) {
            src.width *= -1;
            x = 1-x-w;
        }
        Rectangle dst = {box.x+box.width*x,box.y+box.height*y,box.width*w,box.height*h};
        Color tint = p.color.a ? p.color : color;
        DrawTexturePro(mask,src,dst,(Vector2){0},0,Fade(tint,opacity*tint.a/255));
    }
}

// Where light falls across the threshold, on the same grid as the glass.
static const Vector2 thresholds[KIND_COUNT] = {
    [PINEAPPLE]={163,213}, [MOAI]={174,203}, [TREEDOME]={179,196},
    [ANCHOR_HOME]={122,195}, [PUFF_HOME]={105,156}, [CONE_HOME]={179,207},
    [TOWER_HOME]={166,211}, [KRUSTY_KRAB]={149,184}, [SEED_SHOP]={144,165},
    [BAKERY]={146,198}, [CHUM_BUCKET]={160,207}, [FLOWER_SHOP]={180,166},
    [JUICE_BAR]={152,189}, [ICE_CREAM]={164,192}, [MARKET]={153,201},
    [BOATING_SCHOOL]={151,185}, [LIGHTHOUSE]={174,211}, [HOSPITAL]={169,166},
    [POLICE_STATION]={184,199}, [GYM]={152,189}, [CINEMA]={168,188},
    [JAIL]={196,193}, [MUSEUM]={157,188}, [NET_STORE]={108,178},
    [DAVE_HOME]={119,182}, [JUDY_HOME]={119,182}, [HARRY_HOME]={119,212},
    [FRANK_HOME]={150,189}, [MARTHA_HOME]={119,182}, [TOMMY_HOME]={169,204}, [BILL_HOME]={150,189},
    [CIVILIAN_HOME]={154,200},
    [CIVILIAN_TOWER]={130,192}, [CIVILIAN_BEND]={116,210},
    [CIVILIAN_TERRACE]={169,204}, [CIVILIAN_PIER]={150,189},
    [JENKINS_HOME]={51,176}, [ANGLER_HOME]={194,198}, [SLASHER_HOME]={26,176},
    [FORTUNE_TENT]={166,193}, [CLOCK_TOWER]={148,203},
    [WORKSHOP]={171,194}, [KELPSHAKE]={169,205}, [PERFUME_SHOP]={154,205},
    [RIB_EYE]={152,186}, [HAUNTED_HOUSE]={33,195}, [SPOOKY_HOUSE]={171,209},
    [HAUNTED_FISH_HOUSE]={115,213}, [HAUNTED_OUTHOUSE]={145,214}
};

typedef struct { CityId id; bool site; } LightAddress;

typedef struct {
    Rectangle box;
    int kind;
    int64_t depth;
    int town_index;
    bool preview;
    int facing;
    LightAddress address;
} Sprite;

typedef struct {
    Sprite lots[MAX_OBJECTS+1]; // Fixed Story/Sandbox objects plus placement preview.
    int count;
    HomeView homes;
} LightScene;

static Vector2 frame_point(Rectangle box, int facing, float x, float y)
{
    return (Vector2){box.x+box.width*((facing & 1) ? 220-x : x)/220,box.y+box.height*y/220};
}

static LightAddress light_address(const Game *g, Object o, int index)
{
    // A moving preview keeps the address's dusk phase and construction state
    // even over an empty cell. Original shops retain their own Town indices.
    if (index < 0 && g->mode == STORY && g->city) {
        CityId id = city_at(g->city,(Cell){o.x,o.y});
        bool preview = !id && g->tool == PLACE && o.kind == g->preview.kind &&
                       o.x == g->preview.x && o.y == g->preview.y;
        if (!civilian_house_kind(o.kind)) {
            const CityBranch *b = city_location(g->city,preview ? g->branch_moving : id);
            if (b && chain_kind(b->station) == o.kind) return (LightAddress){b->id,b->construction > 0};
        } else {
            const CityHome *h = city_address(g->city,preview ? g->house_moving : id);
            if (h) return (LightAddress){h->id,h->construction > 0};
        }
    }
    return (LightAddress){0,construction_site(g,o.kind) >= 0};
}

static int light_seed(LightAddress address, int index)
{
    // A stable seed for the dusk animation, never a Town array index.
    return address.id ? (int)(address.id % 65536) : index;
}

// Match town.c's stable footprint-center order, using half cells. The
// placement ghost is last even if it is currently over an invalid cell.
static int visible_sprites(const Game *g, const Art *art, Sprite sprites[MAX_OBJECTS+1], float margin)
{
    Rectangle view = view_bounds();
    Rectangle region = {view.x-margin,view.y-margin,view.width+2*margin,view.height+2*margin};
    int count = 0;
    for (int i = 0; i <= g->town.count && i <= MAX_OBJECTS; ++i) {
        bool preview = i == g->town.count;
        if (preview && (g->tool != PLACE || !(g->pinned || g->over_world))) break;
        if (!preview && i == g->moving) continue;
        Object o = preview ? g->preview : g->town.objects[i];
        if (o.kind < 0 || o.kind >= KIND_COUNT || !art->objects[o.kind].id) continue;
        int facing = preview ? g->preview_flipped : g->town.flipped[i];
        Rectangle box = object_box(g,art,o,facing);
        if (!CheckCollisionRecs(box,region)) continue;
        int64_t depth = preview ? 0 : object_depth(&g->town,i);
        int index = preview ? g->moving : i;
        sprites[count++] = (Sprite){box,o.kind,depth,index,preview,facing,light_address(g,o,index)};
    }
    return count;
}

static bool source_sprite(const LightScene *scene, size_t i, Sprite *s)
{
    if (i < (size_t)scene->count) *s = scene->lots[i];
    else {
        HomeSprite entry = scene->homes.items[i-scene->count];
        const int *timer = home_sprite_timer(entry);
        if (!timer) return false; // Fish and pennants still mask lights behind them.
        bool site = *timer > 0;
        int kind = home_sprite_object(entry).kind;
        if (site && (!entry.branch || (entry.branch->number == 2 &&
            kind != FLOWER_SHOP && kind != PERFUME_SHOP))) return false;
        *s = (Sprite){entry.box,kind,(int64_t)entry.depth,-1,false,
                      home_sprite_facing(entry),{home_sprite_id(entry),site}};
    }
    return windows(s->kind,s->facing)[0].rx != 0;
}

static bool covered(const Game *g, const LightScene *scene, Sprite s, const Art *art, Vector2 p)
{
    if (s.preview || located_address(g,s.address.id)) return false;
    // Foreground performances and finds have a separate pixel cutout.
    if (g->mode == STORY) {
        float base = depth_screen(g->camera,s.depth);
        if (g->gary.visible) {
            Rectangle pet = gary_box(g);
            if (pet.y+pet.height > base && CheckCollisionPointRec(p,pet)) return true;
        }
        if (g->winter.visitor) {
            Rectangle stan = stan_box(g);
            if (stan.y+stan.height > base && CheckCollisionPointRec(p,stan)) return true;
        }
        for (int i = 0; i < haunt_count(g); ++i) {
            const Haunt h = haunt_at(g,i);
            if (h.kind < HAUNT_KINDS || h.opacity <= 0 || haunt_foot(g,&h).y <= base) continue;
            if (CheckCollisionPointRec(p,haunt_box(g,&h)) || CheckCollisionPointRec(p,haunt_dish_box(g,art,i)))
                return true;
        }
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            if (!day_present(&g->day,i) || day_away(&g->day,i) || g->day.visits[i] > 0) continue;
            Rectangle body = resident_box(g,i);
            if (body.y+body.height > base && CheckCollisionPointRec(p,body) && !resident_foreground(g,i))
                return true;
        }
        SceneryHit crate;
        if (pick_clutter(g,art,p,&crate) && clutter_depth(crate) > s.depth) return true;
    }
    for (size_t j = scene->homes.count; j > 0; --j) {
        HomeSprite other = scene->homes.items[j-1];
        if (before_lot(other,s.depth) ||
            (!other.foreground && !other.pennant && other.depth == s.depth &&
             home_sprite_id(other) <= s.address.id)) break;
        if (!other.ride && home_sprite_hit(g,art,other,p)) return true;
    }
    for (int j = 0; j < scene->count; ++j) {
        Sprite other = scene->lots[j];
        if (!other.preview && (other.depth < s.depth ||
            (other.depth == s.depth && (s.address.id || other.town_index <= s.town_index)))) continue;
        Rectangle b = other.box;
        if (p.x < b.x || p.x >= b.x+b.width || p.y < b.y || p.y >= b.y+b.height) continue;
        Object o = other.town_index < 0 ? g->preview : g->town.objects[other.town_index];
        Image mask = other.preview && other.town_index < 0 && orchard_kind(o.kind) ?
                     art->growing_masks[o.kind-APPLE_TREE] : *object_mask(g,art,o,other.facing);
        int x = (int)((p.x-b.x)*mask.width/b.width);
        if (!mask.data || GetImageColor(mask,(other.facing & 1) ? mask.width-1-x : x,
                                        (int)((p.y-b.y)*mask.height/b.height)).a >= 96) return true;
    }
    return false;
}

// A ride turns, so covered() can't tell which part of a pane it hides. Find
// the first one in front of a sprite, to cut out everything from there on.
static size_t ride_ahead(const Game *g, HomeView homes, Sprite s)
{
    size_t i = city_ride_count(g->city) ? 0 : homes.count;
    while (i < homes.count && (!homes.items[i].ride || before_lot(homes.items[i],s.depth) ||
                               !CheckCollisionRecs(homes.items[i].box,s.box))) ++i;
    return i;
}

// The bright part of a pool lands on the ground, behind the moving figures
// and buildings. A separate, weaker wash can fall across their surfaces.
static void begin_mask(const Art *art)
{
    rlDrawRenderBatchActive();
    rlColorMask(false,false,false,false);
    rlClearScreenBuffers(); // With color writes masked, this clears only depth.
    rlEnableDepthTest();
    BeginShaderMode(art->cast->cutout);
    rlPushMatrix();
    rlTranslatef(0,0,.5f);
}

static void end_mask(void)
{
    rlPopMatrix();
    EndShaderMode();
    rlColorMask(true,true,true,true);
    rlDisableDepthMask(); // All overlapping light sources share this cutout.
}

static void mask_light(const Game *g, const Art *art, Rectangle box, int index, HomeView homes, size_t ride)
{
    begin_mask(art);
    draw_light_blockers(g,art,box,index);
    float m = 24*zoom_scale(g->camera.zoom);
    draw_home_blockers(g,art,homes,(Rectangle){box.x-m,box.y-m,box.width+2*m,box.height+2*m},index);
    for (size_t i = ride; i < homes.count; ++i)
        if (homes.items[i].ride) draw_ride(art,homes.items[i].ride,homes.items[i].box,true);
    end_mask();
}

static void unmask_light(void)
{
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    rlDisableDepthTest();
}

// A texture over the whole sprite, with light in several colors.
static bool exposure(int kind) { return kind == TREEDOME || halloween_cast_kind(kind) || haunted_building(kind); }

static void draw_exposure(const Game *g, const Art *art, const LightScene *scene, Sprite s, float brightness)
{
    Texture2D tex = (s.facing & 2) ? art->rear_glass[s.kind] : art->glass[s.kind];
    Rectangle b = s.box;
    if (!tex.id || !CheckCollisionRecs(b,view_bounds())) return;
    if (!s.preview) mask_light(g,art,b,s.town_index,scene->homes,ride_ahead(g,scene->homes,s));
    Rectangle src = {0,0,(s.facing & 1) ? -tex.width : tex.width,tex.height};
    DrawTexturePro(tex,src,b,(Vector2){0},0,Fade(WHITE,brightness));
    if (!s.preview) unmask_light();
}

Color fixture_color(int kind, int mode)
{
    switch (mode) {
    case 1: return (Color){255,143,24,255};
    case 2: return (Color){35,244,238,255};
    case 3: return (Color){255,64,126,255};
    case 4: return (Color){159,83,255,255};
    }
    switch (kind) {
    case STREET_LIGHT: case TWIN_LIGHT: return (Color){255,173,210,255};
    case SUNSET_LIGHT: return (Color){255,178,54,255};
    case TIKI_TORCH: case JACK_LANTERN: return (Color){255,105,19,255};
    case GAS_LAMP: return (Color){255,185,63,255};
    default: return (Color){255,207,96,255};
    }
}

static float power_at(int kind, int index, float night)
{
    float phase = (index+1)*2.39996f + kind*.71f;
    return smooth((night-.21f-.13f*sinf(phase))/.52f);
}

// The foot of a lamp, the threshold of a building or the center of the
// glass lawn. Cast shadows from here, even when light fans past the door.
static Vector2 ground_point(int k, Rectangle box, int facing)
{
    if (k == TREEDOME) return frame_point(box,facing,(facing & 2) ? 114 : 106,139);
    if (!(facing & 2) && thresholds[k].x)
        return frame_point(box,facing,thresholds[k].x,thresholds[k].y);
    const Pane *row = windows(k,facing);
    if (row[0].color.a) return frame_point(box,facing,110+220*catalog[k].foot,220*catalog[k].anchor);
    int n = 0;
    float x = 0;
    while (n < PANES && row[n].rx) x += row[n++].x;
    return frame_point(box,facing,n ? x/n : 110,220*catalog[k].anchor);
}

static float pool_radius(int k, float z)
{
    // At 1x the lawn itself has a radius of 122; leave another 3.5
    // projected tiles for a soft fade into the sand outside the glass.
    switch (k) {
    case TREEDOME: return 288*z;
    case JACK_LANTERN: return 116*z;
    case TWIN_LIGHT: return 198*z;
    case FORTUNE_TABLE: return 104*z;
    case TIKI_TORCH: case LANTERN: return 146*z;
    case HOLIDAY_TREE: case GARLAND_POLE: case SNOW_GLOBE: return 88*z;
    case LAWN_REINDEER: return 60*z;
    default: return z*(light_type(k) >= 0 ? 172 : fminf(188,108+.38f*catalog[k].width));
    }
}

float light_source(const Game *g, const Art *art, Object o, int index, int facing, Vector2 *foot, float *range)
{
    int k = o.kind;
    const Pane *row = windows(k,facing);
    if (!row[0].rx) return 0;
    LightAddress address = light_address(g,o,index);
    if (address.site) return 0;
    float power = power_at(k,light_seed(address,index),night_amount(g->sky_ticks));
    if (!power) return 0;
    Rectangle box = object_box(g,art,o,facing);
    float z = zoom_scale(g->camera.zoom);
    *foot = ground_point(k,box,facing);
    *range = pool_radius(k,z);
    if (k == TREEDOME) return power*.65f;
    if (light_type(k) >= 0) {
        int mode = index < 0 ? 0 : g->town.light_mode[index];
        if (mode == 5) return 0;
        return mode >= 6 ? power*.5f : power;
    }
    return power*(k == PINEAPPLE && party_active(g) ? .78f : .45f);
}

// Stretch the soft kernel from a narrow bulb or pane to a wider landing.
// The center line follows the source even on a mirrored shade. Subdivide
// the taper so texture interpolation stays smooth across the diagonals.
static void downlight(const Art *art, Vector2 from, Vector2 to, float radius, Color light, float energy)
{
    float height = to.y-from.y;
    if (height <= 0 || energy < .004f || !art->spill.id) return;
    enum { BANDS = 8 };
    Color tint = ColorLerp(BLACK,light,energy);
    rlSetTexture(art->spill.id);
    rlBegin(RL_QUADS);
    rlColor4ub(tint.r,tint.g,tint.b,255);
    for (int i = 0; i < BANDS; ++i) {
        for (int j = 0; j < 4; ++j) {
            float v = (i+(j == 1 || j == 2))/(float)BANDS;
            float t = v*1.6f-.3f;
            float width = radius*(.21f+.79f*v);
            float x = from.x+(to.x-from.x)*t;
            rlTexCoord2f(j >= 2 ? 1 : 0,v);
            rlVertex2f(x+(j >= 2 ? width : -width),from.y+height*t);
        }
    }
    rlEnd();
    rlSetTexture(0);
}

// The strongest light painted on the sprite. By name, since the shades of
// other buildings follow from their kind number.
static Color haunted_color(int kind)
{
    switch (kind) {
    case RIB_EYE: return (Color){96,255,140,255};
    case HAUNTED_HOUSE: return (Color){255,150,50,255};
    case SPOOKY_HOUSE: return (Color){214,255,90,255};
    case HAUNTED_FISH_HOUSE: return (Color){204,255,80,255};
    case HAUNTED_OUTHOUSE: return (Color){255,170,60,255};
    default: return (Color){90,255,90,255}; // Cauldron
    }
}

typedef enum { GROUND_LIGHT, LIT_GLASS, SOFT_LIGHT } LightPass;

// Each shade or window has its own glow and soft path to the ground.
// Nearby bulbs share a footprint rather than stacking hotspots.
static void source_glow(const Art *art, const Pane *row, Rectangle box, int facing, Vector2 foot,
                        float radius, Color light, float brightness, bool lamp)
{
    int n = 0;
    while (n < PANES && row[n].rx) ++n;
    if (!n) return;
    float weight = brightness/sqrtf(n);
    float r = radius*(lamp ? .45f : .54f);
    for (int j = 0; j < n; ++j) {
        Vector2 p = frame_point(box,facing,row[j].x,row[j].y);
        if (row[j].color.a) {
            // A bauble lights little more than the twig it hangs from.
            float halo = row[j].rx*box.width/110+.075f*radius;
            spill(art,p,halo,halo,row[j].color,brightness*.32f*row[j].color.a/255);
            continue;
        }
        Vector2 landing = {p.x+(foot.x-p.x)*(lamp ? 0 : .35f),foot.y};
        spill(art,p,r,r,light,weight*(lamp ? .20f : .11f));
        downlight(art,p,landing,radius*.56f,light,weight*(lamp ? .21f : .11f));
    }
    spill(art,foot,radius,radius*.56f,light,brightness*(lamp ? .11f : .09f));
}

static Color jukebox_color(float time)
{
    return ColorLerp((Color){244,92,180,255},(Color){100,241,247,255},.5f+.5f*sinf(time*3));
}

// Projector bulbs and the launch beacon emit their own light. Keep the
// exhaust on the street pass, where the sky can shade it.
static bool outing_lot(const Game *g, Sprite s)
{
    return !s.preview && g->mode == STORY && g->day.outing.inside == OUTING_PAIR &&
           s.kind == lot_kinds[outing_defs[g->day.outing.kind].lot];
}

static void outing_bulbs(const Game *g, const Art *art, const LightScene *scene, Sprite s, float time)
{
    if (!outing_lot(g,s)) return;
    Rectangle box = s.box;
    bool flip = s.facing & 1;
    Color gold = {255,216,85,255};
    if (s.kind == CINEMA && s.facing < 2) {
        float scale = box.width/450;
        for (int i = 0; i < 7; ++i) {
            Vector2 p = {box.x+(flip ? 90 : 360)*scale,box.y+(240+22.5f*i)*scale};
            if (covered(g,scene,s,art,p)) continue;
            float light = .5f+.5f*cosf(time*4*PI-i*2*PI/3);
            DrawCircleV(p,16*scale,Fade(gold,.28f*light));
            DrawCircleV(p,7*scale,ColorLerp(gold,WHITE,light));
        }
    } else if (s.kind == ROCKET) {
        float scale = box.width/321;
        Vector2 p = {box.x+(flip ? 227 : 94)*scale,box.y+8*scale};
        if (covered(g,scene,s,art,p)) return;
        float pulse = .5f+.5f*sinf(time*4*PI);
        DrawCircleV(p,(14+9*pulse)*scale,Fade(gold,.3f));
        DrawCircleV(p,9*scale,ColorLerp(gold,WHITE,pulse));
    }
}

static void illuminate(const Game *g, const Art *art, const LightScene *scene,
                       Sprite s, float night, float z, float time, LightPass pass)
{
    int k = s.kind;
    const Pane *row = windows(k,s.facing);
    if (!row[0].rx || s.address.site) return;
    if (s.preview && preview_result(g) != PLACE_OK) return;
    bool glass = pass == LIT_GLASS;
    bool ground = pass == GROUND_LIGHT;
    if (k == PINEAPPLE && party_active(g)) {
        // The overlay darkens the house itself, but the dance lights are emissive.
        Rectangle box = party_box(g,s.box);
        bool mirrored = s.facing & 1;
        Vector2 window = frame_point(box,s.facing,row[0].x,row[0].y);
        if (glass && !covered(g,scene,s,art,window)) draw_party(g,box,mirrored);
        if (!glass) {
            float pulse;
            Color color = party_color(g,&pulse);
            Vector2 foot = {window.x,box.y+box.height*.91f};
            float power = night*(s.preview ? .55f : 1);
            if (ground) ground_spill(art,foot,162*z,color,power*(.25f+.16f*pulse));
            else {
                spill(art,foot,162*z,79*z,color,power*.07f);
                downlight(art,window,foot,102*z,color,power*(.08f+.09f*pulse));
                spill(art,window,123*z,115*z,color,power*(.12f+.10f*pulse));
            }
        }
        return;
    }
    bool lamp = light_type(k) >= 0;
    // Use the persistent town index rather than the culled list index:
    // panning past a neighbor must never reset a light's phase or color.
    int seed = light_seed(s.address,s.town_index);
    float phase = (seed+1)*2.39996f + k*.71f;
    float brightness = power_at(k,seed,night);
    if (s.preview) brightness *= .55f;
    Color light = ColorLerp((Color){255,149,73,255},(Color){255,211,142,255},.5f+.45f*sinf(k*2.7f));
    if (k == DUTCHMAN_STATUE) light = (Color){87,255,140,255};
    if (halloween_kind(k)) light = haunted_color(k);
    if (k == JUKEBOX) light = jukebox_color(time);
    // Colored bulbs add up to a warm white. The globe's light comes off its snow.
    if (row[0].color.a) light = k == SNOW_GLOBE ? (Color){206,228,255,255} : (Color){255,192,108,255};
    if (halloween_cast_kind(k)) light = cast_color(k);
    if (lamp) {
        int mode = s.town_index < 0 ? 0 : g->town.light_mode[s.town_index];
        if (mode == 5) return;
        if (mode >= 6) {
            brightness *= .5f;
            mode -= 6;
        }
        light = fixture_color(k,mode);
    }
    if (!brightness) return;
    Rectangle b = s.box;
    if (glass && g->mode == STORY && !s.preview) {
        const CityBranch *branch = city_location(g->city,s.address.id);
        ShopBadge badge = shop_badge(g,k,b,s.facing,branch,false);
        if (badge.number && !covered(g,scene,s,art,badge.center))
            draw_shop_badge(g,art,badge,Fade(WHITE,.90f*brightness),true);
    }
    if (k == KRUSTY_KRAB && !ground && art->marquee.id && grill_marquee(city_location(g->city,s.address.id))) {
        float u = (s.facing & 1) ? 198 : 484;
        Vector2 top = {b.x+u*b.width/682,b.y+96*b.height/546};
        if (!covered(g,scene,s,art,top)) {
            if (glass) draw_marquee(art,b,s.facing,false,Fade(WHITE,.88f*brightness));
            else spill(art,top,41*z,47*z,(Color){255,123,54,255},.16f*brightness);
        }
    }
    float radius = pool_radius(k,z);
    Vector2 foot = ground_point(k,b,s.facing);
    if (k == TREEDOME) {
        Color garden = {255,203,72,255};
        if (glass) draw_exposure(g,art,scene,s,brightness);
        else if (ground) ground_spill(art,foot,radius,garden,brightness*.86f);
        else {
            // A little reflected light reaches people walking along the rim.
            Vector2 rim = {foot.x,foot.y+radius*.21f};
            spill(art,rim,radius,radius*.37f,garden,brightness*.075f);
            if (!(s.facing & 2)) {
                Vector2 door = frame_point(b,s.facing,thresholds[k].x,thresholds[k].y);
                spill(art,door,148*z,77*z,light,brightness*.14f);
            }
        }
        return;
    }
    float pulse = sinf(time*2+phase)*.022f + sinf(time*5.7f-phase)*.012f;
    brightness *= lamp ? .96f+pulse : .98f+.014f*sinf(time*1.25f+phase);
    // Let the pool reach beyond the foundation instead of losing its
    // brightest part behind the walls. The air wash still meets the sill.
    if (!lamp && thresholds[k].x)
        foot.y = fmaxf(foot.y,b.y+b.height*.92f)+radius*.12f;
    if (ground) ground_spill(art,foot,radius,light,brightness*(lamp ? .39f : .34f));
    else if (glass && exposure(k)) draw_exposure(g,art,scene,s,brightness*.92f);
    else if (glass) {
        unsigned visible = 0;
        for (int j = 0; j < PANES && row[j].rx; ++j) {
            Vector2 p = frame_point(b,s.facing,row[j].x,row[j].y);
            if (!covered(g,scene,s,art,p)) visible |= 1u<<j;
        }
        Color material = ColorLerp(light,(Color){255,239,181,255},lamp ? .26f : .13f);
        pane_tint(art,k,b,material,brightness*(lamp ? .89f : .88f),visible,s.facing);
        if (k == WITCH_CAULDRON && visible) draw_brew(g,s.facing,b,.8f*brightness);
    } else source_glow(art,row,b,s.facing,foot,radius,light,brightness,lamp);
}

void draw_sky(int ticks)
{
    float night = night_amount(ticks), twilight = dusk_amount(ticks);
    if (!night && !twilight) return;
    sky(night,twilight,morning_sky(ticks));
}

// The compact construction signs need contrast at minimum zoom. Pick out just
// the ink on each visible sign; the site still has no lit glass or spill.
static void site_ink(const Game *g, const Art *art, const LightScene *scene, Sprite s,
                     HomeSprite home, float night)
{
    const CityBranch *b = home.branch;
    ShopBadge badge = shop_badge(g,s.kind,s.box,s.facing,b,false);
    float opacity = .6f*night;
    if (!covered(g,scene,s,art,badge.center))
        draw_shop_badge(g,art,badge,Fade(WHITE,opacity),true);
    Rectangle sign = home_barricade(g,home,badge);
    Vector2 center = {sign.x+sign.width*.5f,sign.y+sign.height*.5f};
    if (!covered(g,scene,s,art,center))
        draw_site_timer(g,art,sign,b->construction,branch_target(b->station,b->number),
                        city_work_queued(g->city,&g->day,&b->construction),opacity);
}

// The street has the ghosts see-through, darkened by the sky. Lay their own
// colors over that, so what shines behind them still shows, and add a rim in
// the green that's painted around their houses. A dish catches some of it.
static void ghost_glow(const Game *g, const Art *art, HomeView homes, float lit, float night, float z)
{
    const Color rim = {92,247,112,255}, body = {226,244,255,255};
    const Color dish = ColorLerp(WHITE,(Color){170,208,196,255},lit);
    for (int i = 0; i < haunt_count(g); ++i) {
        const Haunt h = haunt_at(g,i);
        if (h.kind >= HAUNT_KINDS && h.kind != H_ANGLER_GUEST) continue;
        if (h.opacity <= 0 || !CheckCollisionRecs(haunt_reach(g,&h),view_bounds())) continue;
        const float power = h.opacity*lit;
        begin_mask(art);
        draw_haunt_blockers(g,art,homes,i);
        end_mask();
        begin_spill();
        if (h.kind == H_ANGLER_GUEST) {
            Vector2 lamp = angler_lamp(g,art,&h);
            spill(art,lamp,28*z,28*z,(Color){112,251,200,255},.48f*night*h.opacity);
            spill(art,lamp,10*z,10*z,(Color){247,255,162,255},night*h.opacity);
            EndBlendMode();
            unmask_light();
            continue;
        }
        draw_haunt_aura(g,art,&h,Fade(rim,.55f*power));
        EndBlendMode();
        draw_haunt(g,art,&h,Fade(body,.55f*power));
        // Sooner than the glow, or windows that light up early would shine through it.
        draw_haunt_dish(g,art,i,Fade(dish,h.opacity*fminf(1,5*lit)));
        unmask_light();
    }
}

static void ghost_ground(const Game *g, const Art *art, float lit, float z)
{
    for (int i = 0; i < haunt_count(g); ++i) {
        const Haunt h = haunt_at(g,i);
        if (h.kind >= HAUNT_KINDS) continue;
        ground_spill(art,haunt_foot(g,&h),74*z,(Color){92,247,112,255},.3f*lit*h.opacity);
    }
}

void draw_scene_lighting(const Game *g, const Art *art, HomeView homes)
{
    draw_sky(g->sky_ticks);
    float night = night_amount(g->sky_ticks);
    bool outing = g->mode == STORY && g->day.outing.inside == OUTING_PAIR;
    if (night <= .08f && !outing) return;
    float z = zoom_scale(g->camera.zoom);
    float time = (float)((double)g->clock.ticks+g->clock.remainder)/SIM_HZ;
    LightScene scene;
    scene.homes = homes;
    scene.count = visible_sprites(g,art,scene.lots,200*z);
    size_t count = scene.count+homes.count;
    if (night <= .08f) {
        for (int i = 0; i < scene.count; ++i) {
            if (!outing_lot(g,scene.lots[i])) continue;
            size_t ride = ride_ahead(g,homes,scene.lots[i]);
            if (ride < homes.count) mask_light(g,art,view_bounds(),MASK_FOREGROUND,homes,ride);
            outing_bulbs(g,art,&scene,scene.lots[i],time);
            if (ride < homes.count) unmask_light();
        }
        return;
    }
    Sprite s;
    size_t first = 0;
    while (first < count && !source_sprite(&scene,first,&s)) ++first;
    if (first == count && !haunt_count(g)) return;
    const float haunting = fminf(1,1.6f*fmaxf(0,night-.08f)); // From nothing when this pass sets in.
    Rectangle view = view_bounds();
    mask_light(g,art,view,MASK_STREET,homes,homes.count);
    rlSetBlendFactorsSeparate(RL_ONE_MINUS_DST_COLOR,RL_ONE_MINUS_SRC_ALPHA,RL_ZERO,RL_ONE,
                              RL_FUNC_ADD,RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    for (size_t i = first; i < count; ++i)
        if (source_sprite(&scene,i,&s)) illuminate(g,art,&scene,s,night,z,time,GROUND_LIGHT);
    ghost_ground(g,art,haunting,z);
    EndBlendMode();
    unmask_light();
    // Reuse a single foreground cutout across panes. Only a building behind
    // a ride adds to it. The full exposures of the Treedome and Halloween
    // buildings need their own depth-ordered blocker pass.
    const size_t none = SIZE_MAX;
    size_t masked = none;
    for (size_t i = first; i < count; ++i) {
        if (!source_sprite(&scene,i,&s) || s.preview || !CheckCollisionRecs(view,s.box)) continue;
        size_t mask = g->mode == STORY && !exposure(s.kind) ? ride_ahead(g,homes,s) : none;
        if (mask != masked && masked != none) unmask_light();
        if (mask != masked && mask != none) mask_light(g,art,view,MASK_FOREGROUND,homes,mask);
        masked = mask;
        if (s.address.site && i >= (size_t)scene.count)
            site_ink(g,art,&scene,s,homes.items[i-scene.count],night);
        else illuminate(g,art,&scene,s,night,z,time,LIT_GLASS);
        if (outing) outing_bulbs(g,art,&scene,s,time);
    }
    if (masked != none) unmask_light();
    ghost_glow(g,art,homes,haunting,night,z);
    begin_spill();
    for (size_t i = first; i < count; ++i)
        if (source_sprite(&scene,i,&s) && !s.preview) illuminate(g,art,&scene,s,night,z,time,SOFT_LIGHT);
    EndBlendMode();
}

void draw_lighting(const Game *g, const Art *art)
{
    HomeView homes = scene_homes(g,art);
    draw_scene_lighting(g,art,homes);
    free_home_view(homes);
}

// The pool is on the street, but draw the illuminated glass over the
// translucent placement sprite so it remains visible while dragging.
void preview_light(const Game *g, const Art *art, Rectangle box)
{
    float night = night_amount(g->sky_ticks);
    if (night <= .08f || !windows(g->preview.kind,g->preview_flipped)[0].rx) return;
    Sprite s = {box,g->preview.kind,0,g->moving,true,g->preview_flipped,
                light_address(g,g->preview,g->moving)};
    float z = zoom_scale(g->camera.zoom);
    float time = (float)((double)g->clock.ticks+g->clock.remainder)/SIM_HZ;
    illuminate(g,art,NULL,s,night,z,time,LIT_GLASS);
    begin_spill();
    illuminate(g,art,NULL,s,night,z,time,SOFT_LIGHT);
    EndBlendMode();
}

void island_light(const Game *g, const Art *art, int kind, Rectangle box, bool flipped)
{
    bool torch = kind == TIKI_TORCH;
    float time = (float)((double)g->clock.ticks+g->clock.remainder)/SIM_HZ;
    float power = night_amount(g->sky_ticks);
    Vector2 foot = ground_point(kind,box,flipped);
    Color color = torch ? (Color){255,162,52,255} : jukebox_color(time);
    Color material = torch ? (Color){255,243,154,255} : ColorLerp(color,(Color){255,239,181,255},.13f);
    float radius = pool_radius(kind,box.width/catalog[kind].width);
    pane_tint(art,kind,box,material,power,15,flipped);
    begin_spill();
    ground_spill(art,foot,radius,color,power*.36f);
    source_glow(art,panes[kind],box,flipped,foot,radius,color,power,torch);
    EndBlendMode();
}

void lamp_preview(const Art *art, int kind, int mode, Rectangle box, bool flipped)
{
    if (mode == 5 || light_type(kind) < 0) return;
    Color color = fixture_color(kind,mode%6);
    float intensity = mode >= 6 ? .5f : 1;
    pane_tint(art,kind,box,ColorLerp(color,(Color){255,239,181,255},.26f),intensity*.89f,15,flipped);
    Vector2 foot = ground_point(kind,box,flipped);
    float radius = fminf(108,pool_radius(kind,.60f));
    begin_spill();
    source_glow(art,panes[kind],box,flipped,foot,radius,color,intensity,true);
    spill(art,foot,radius,radius*.51f,color,intensity*.31f);
    EndBlendMode();
}
