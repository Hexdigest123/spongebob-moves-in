#include "render/party.h"

#include <math.h>

static const Color lights[] = {
    {255, 66, 166, 255}, {81, 255, 231, 255}, {255, 236, 66, 255}, {178, 98, 255, 255}
};

float party_seconds(const Game *g)
{
    return fmodf((g->party_ticks+(float)g->clock.remainder)/SIM_HZ,PARTY_LOOP);
}

static float beat_time(const Game *g)
{
    float seconds = party_seconds(g);
    // The edit in the linked recording advances the bass by about 90 ms
    // after the intro. Ease into the second beat grid across the break.
    float offset = .088f*fminf(1,fmaxf(0,seconds-12)) - seconds*.0006f;
    return fmodf((seconds+offset)/PARTY_BEAT,4.f);
}

Rectangle party_box(const Game *g, Rectangle box)
{
    if (!party_active(g)) return box;
    float t = beat_time(g);
    t -= floorf(t);
    // Kick, then a smaller elastic rebound around the footprint center.
    float kick = sinf(4 * PI * t) * (1-t) * (1-t);
    float dw = box.width * .026f * kick, dh = -box.height * .021f * kick;
    box.x -= dw * .5f;
    box.y -= dh * catalog[PINEAPPLE].anchor;
    box.width += dw;
    box.height += dh;
    return box;
}

static void note(Vector2 p, float size, Color ink, Color light)
{
    Vector2 top = {p.x + .21f*size, p.y - size};
    Vector2 tip = {top.x + .43f*size, top.y + .26f*size};
    Vector2 base = {top.x, p.y};
    for (int i = 0; i < 2; ++i) {
        Color c = i ? light : ink;
        float w = (i ? .18f : .38f) * size;
        DrawLineEx(base, top, w, c);
        DrawLineEx(top, tip, w, c);
        DrawCircleV(top, w/2, c);
        DrawCircleV(tip, w/2, c);
        DrawCircleV(p, (i ? .30f : .40f) * size, c);
    }
}

Color party_color(const Game *g, float *pulse)
{
    float beat = beat_time(g);
    int step = (int)beat;
    float phase = beat - step;
    *pulse = (1-phase) * (1-phase);
    return ColorLerp(lights[step],lights[(step+1)%4],fmaxf(0,4*phase-3));
}

void draw_party(const Game *g, Rectangle box, bool flipped)
{
    if (!party_active(g)) return;
    float beat = beat_time(g);
    int step = (int)beat;
    float phase = beat - step;
    float pulse;
    Color light = party_color(g,&pulse);

    // Glass and chimney mouth in the supplied 268 x 474 PineappleHouse frame.
    float x = box.width/268, y = box.height/474;
    Vector2 glass = {box.x + (flipped ? 157 : 111)*x, box.y + 289*y};
    DrawCircleGradient(glass, (88 + 57*pulse)*x, Fade(light,.39f), Fade(light,0));
    DrawRing(glass, (33+38*phase)*x, (36+38*phase)*x, 0, 360, 48, Fade(light,pulse*.62f));
    DrawCircleV(glass,16*x,ColorLerp(light,WHITE,.07f+.21f*pulse));
    DrawCircleV((Vector2){glass.x-6*x,glass.y-7*y}, 3.5f*x,Fade(WHITE,.66f));

    // One note escapes on each kick. Let the previous one drift away.
    for (int i = 0; i < 2; ++i) {
        if (g->party_ticks < i * PARTY_BEAT * SIM_HZ) break;
        float age = (phase+i)*.5f;
        float swell = sinf(PI*age);
        int color = (step+4-i)%4;
        float offset = 251 + 53*age + 19*sinf(2*PI*age + color*PI);
        Vector2 p = {box.x + (flipped ? 268-offset : offset)*x,
                     box.y + (172 - 143*age)*y};
        if (swell > .02f) note(p, x*32*sqrtf(swell), (Color){41,24,76,255}, lights[color]);
    }
}
