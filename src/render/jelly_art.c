/* Small world-space swimmers. Local coordinates are relative to the bell,
 * so a contraction can lift the rim while the tentacle tips trail behind. */
#include "render/jellies.h"

#include <math.h>
#include <rlgl.h>

typedef struct { Color ink, low, bell, light; } Ink;

static const Ink inks[] = {
    {{135,28,102,255}, {216,47,145,255}, {255,119,189,255}, {255,193,222,255}},
    {{35,63,144,255}, {40,120,222,255}, {83,199,251,255}, {167,241,255,255}},
    {{89,45,138,255}, {136,72,206,255}, {199,136,250,255}, {235,186,255,255}},
    {{140,64,33,255}, {236,104,39,255}, {255,188,51,255}, {255,232,128,255}}
};

static void streamer(float x, float length, float phase, Ink p)
{
    float swing = 11*sinf(phase);
    Vector2 a = {x,18}, b = {x+swing*1.6f,37};
    Vector2 c = {x-swing*1.7f,53}, tip = {x+swing*.83f,length};
    for (int pass = 0; pass < 2; ++pass) {
        float width = pass ? 5 : 10;
        Color tint = pass ? p.bell : p.ink;
        DrawSplineSegmentBezierCubic(a,b,c,tip,width,tint);
        DrawCircleV(tip,width/2,tint);
    }
}

void draw_jelly(Vector2 center, float size, float angle, float phase, int palette, float opacity)
{
    draw_shaded_jelly(center,size,angle,phase,palette,opacity,1);
}

void draw_shaded_jelly(Vector2 center, float size, float angle, float phase, int palette, float opacity, float light)
{
    Ink p = inks[palette];
    Color tint = ColorLerp((Color){0,12,54,255},WHITE,light);
    p.ink = ColorAlpha(ColorTint(p.ink,tint),opacity);
    p.low = ColorAlpha(ColorTint(p.low,tint),opacity);
    p.bell = ColorAlpha(ColorTint(p.bell,tint),opacity);
    p.light = ColorAlpha(ColorTint(p.light,tint),opacity);
    float squeeze = cosf(phase);
    float wide = 1-.105f*squeeze;
    rlPushMatrix();
    rlTranslatef(center.x,center.y,0);
    rlRotatef(angle,0,0,1);
    rlScalef(size*.01f,size*.01f,1);
    for (int i = 0; i < 4; ++i) {
        float lag = phase - i*.83f;
        float length = (i == 1 || i == 2 ? 80 : 64) + 6*sinf(lag);
        streamer((i-1.5f)*18*wide,length,lag,p);
    }
    rlScalef(wide,1+.12f*squeeze,1);
    // Broad scalloped rim, a darker inside edge and a pearl highlight.
    DrawEllipseV((Vector2){0,0},50,40,p.ink);
    DrawEllipseV((Vector2){0,1},46,37,p.low);
    DrawEllipseV((Vector2){-3,-4},42,32,p.bell);
    DrawEllipseV((Vector2){-10,-13},30,19,p.light);
    DrawEllipseV((Vector2){0,18},46,16,p.ink);
    DrawEllipseV((Vector2){0,18},42,12,p.low);
    DrawEllipseV((Vector2){0,12},44,13,p.bell);
    DrawEllipseV((Vector2){-27,5},9,7,p.low);
    DrawEllipseV((Vector2){5,-11},11,9,p.low);
    DrawEllipseV((Vector2){26,5},7,6,p.low);
    DrawEllipseV((Vector2){-21,-19},10,6,ColorAlpha(tint,opacity));
    DrawCircleV((Vector2){-33,-10},3.5f,ColorAlpha(tint,opacity));
    rlPopMatrix();
}
