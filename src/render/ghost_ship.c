#include "render/flyby.h"
#include "render/lighting.h"

#include <math.h>
#include <rlgl.h>

// tools/ghost_ship.py describes the sheet.
enum { SHIP_W = 552, SHIP_H = 587, WHEEL_X = 2, WHEEL_Y = 222, WHEEL_W = 134, WHEEL_H = 208 };
enum { SHIP = 225 }; // Width on the street at 100%.
static const Vector2 keel = {290,500};

static float now(const Game *g)
{
    return g->flyby.ticks-1+(float)g->clock.remainder;
}

static Vector2 on_screen(const Game *g, Flight f)
{
    Vector2 p = cell_screen(g->camera,f.at.x,f.at.y);
    p.y -= f.height*zoom_scale(g->camera.zoom);
    return p;
}

static void ship_layer(const Game *g, Texture2D ship, Flight s, Rectangle src, Vector2 at, Color tint)
{
    float k = SHIP*zoom_scale(g->camera.zoom)/SHIP_W;
    float x = s.left ? SHIP_W-at.x-src.width : at.x, middle = s.left ? SHIP_W-keel.x : keel.x;
    Vector2 p = on_screen(g,s);
    Rectangle dst = {p.x,p.y,src.width*k,src.height*k};
    if (s.left) src.width *= -1;
    DrawTexturePro(ship,src,dst,(Vector2){(middle-x)*k,(keel.y-at.y)*k},s.left ? -s.tilt : s.tilt,tint);
}

void draw_ship(const Game *g, const Art *art)
{
    if (!g->flyby.ticks) return;
    Flight s = flyby_ship(&g->flyby,g->clock.remainder);
    float t = now(g);
    float glow = fminf(1,1.7f*s.fade)*(.90f+.07f*sinf(t*.11f)+.03f*sinf(t*.47f));
    float hull = fmaxf(0,1.35f*s.fade-.35f);
    Color light = Fade(WHITE,glow), wood = Fade(bubble_tint(g->sky_ticks),hull);
    int step = (int)(5*s.path+t*.22f)%12;
    Vector2 wheel = {WHEEL_X,WHEEL_Y};
    Rectangle board = {(float)(step%3*WHEEL_W),(float)(step/3*WHEEL_H),WHEEL_W,WHEEL_H};
    Texture2D ship = art->ghost_ship;
    ship_layer(g,ship,s,(Rectangle){SHIP_W,0,SHIP_W,SHIP_H},(Vector2){0},light);
    board.x += 2*SHIP_W;
    ship_layer(g,ship,s,board,wheel,light);
    board.x += 3*WHEEL_W;
    ship_layer(g,ship,s,board,wheel,wood);
    ship_layer(g,ship,s,(Rectangle){0,0,SHIP_W,SHIP_H},(Vector2){0},wood);
}

Skipper ship_captain(const Game *g)
{
    (void)g; // Reserved for the Halloween event, not the calendar date.
    return DUTCHMAN;
}

// Draw in rows so the tail can wave and trail behind.
static void dutchman(const Game *g, const Art *art, Captain c)
{
    enum { DUTCH_W = 232, DUTCH_H = 298, DUTCH_ROWS = 32, TALL = 128 };
    static const Vector2 foot = {100,290}, chest = {112,150};
    float k = TALL*zoom_scale(g->camera.zoom)*c.size/DUTCH_H, t = now(g);
    float side = c.flight.left ? -1 : 1, a = c.flight.tilt*DEG2RAD, co = cosf(a), si = sinf(a);
    float wide = 1-.55f*(c.stretch-1);
    Vector2 p = on_screen(g,c.flight);
    float dive = c.dive*c.dive;
    rlSetTexture(art->dutchman.id);
    rlBegin(RL_QUADS);
    for (int i = 0; i < DUTCH_ROWS; ++i)
        for (int j = 0; j < 4; ++j) {
            float v = (i+(j == 1 || j == 2))/(float)DUTCH_ROWS;
            bool right = (j >= 2) != c.flight.left;
            float tail = fmaxf(0,(v-.58f)/.42f);
            tail *= tail;
            float x = (right ? DUTCH_W : 0)-chest.x, y = v*DUTCH_H-chest.y;
            x = x*wide+tail*(15*sinf(5*v-t*.21f)-46*dive);
            y = y*c.stretch-tail*24*dive;
            float px = co*x-si*y+chest.x-foot.x, py = si*x+co*y-(foot.y-chest.y)*c.stretch;
            rlColor4ub(255,255,255,(unsigned char)(255*c.flight.fade*(.95f-.25f*tail)));
            rlTexCoord2f(right,v);
            rlVertex2f(p.x+side*px*k,p.y+py*k);
        }
    rlEnd();
    rlSetTexture(0);
}

void draw_captain(const Game *g, const Art *art, Captain c)
{
    if (ship_captain(g) != DUTCHMAN) return;
    dutchman(g,art,c);
    // Let his eyes and beard shine through the same blue wash as the
    // houses. Keep both layers in depth order when he dives into town.
    if (c.flight.height < 116 && !art->cast->masking) {
        BeginBlendMode(BLEND_ADDITIVE);
        c.flight.fade *= .80f;
        dutchman(g,art,c);
        EndBlendMode();
    }
}

Texture2D drop_icon(const Art *art, int item)
{
    return item == DROP_COINS ? art->ui[UI_COINS] : item == DROP_PART ? art->ui[UI_OPTIONS] :
           item == DROP_WOOD ? art->ui[UI_DRIFTWOOD] : art->food[item];
}

static float age(const Game *g, StreetDrop a)
{
    return g->flyby.drop == a.id ? now(g)-FLYBY_BOO : 100;
}

Rectangle drop_box(const Game *g, int slot)
{
    StreetDrop a = g->day.drops[slot];
    if (!a.id || a.stored || age(g,a) < 64) return (Rectangle){0};
    float z = zoom_scale(g->camera.zoom), radius = fminf(32,18+8*z);
    Vector2 p = cell_screen(g->camera,a.at.x,a.at.y);
    return (Rectangle){p.x-radius,p.y-2*radius-5*z,2*radius,2*radius};
}

static void draw_drop(const Game *g, const Art *art, int slot)
{
    StreetDrop a = g->day.drops[slot];
    float t = age(g,a), z = zoom_scale(g->camera.zoom);
    if (!a.id || a.stored || t <= 6) return;
    Texture2D tex = drop_icon(art,a.item);
    Color tint = bubble_tint(g->sky_ticks);
    Rectangle b = drop_box(g,slot);
    float in = fminf(1,fmaxf(0,(t-64)/12));
    Vector2 q = {b.x+b.width*.5f,b.y+b.height*.5f}, p = q;
    float size = 25*z*fminf(1,(t-3)/7), tilt = 0;
    if (in < 1) {
        Flight r;
        if (!flyby_reward(&g->flyby,g->clock.remainder,&r)) return;
        // Follow the actual landing cell, including a nearby free tile
        // when there is a building or another pickup at their feet.
        r.at.x += (a.at.x-r.at.x)*r.path;
        r.at.y += (a.at.y-r.at.y)*r.path;
        Vector2 ground = cell_screen(g->camera,r.at.x,r.at.y);
        float near = fmaxf(0,1-r.height/60);
        DrawEllipseV(ground,10*z*near,2.8f*z*near,Fade((Color){37,26,68,255},.33f*(1-in)));
        p.x = ground.x+(q.x-ground.x)*in;
        p.y = q.y*in+(ground.y-r.height*z-size*.42f)*(1-in);
        tilt = r.tilt;
    }
    if (in > 0) {
        float s = b.width*.5f*in*(1+.22f*sinf(PI*in));
        Color sea = ColorTint((Color){27,90,116,255},tint);
        DrawCircleV((Vector2){q.x,q.y+2},s+1,ColorAlpha(sea,.36f));
        DrawCircleV(q,s,ColorAlpha(ColorTint((Color){73,231,236,255},tint),.75f));
        DrawRing(q,fmaxf(0,s-1),s+2,0,360,48,sea);
        Texture2D bubble = art->ui[UI_BUBBLE];
        DrawTexturePro(bubble,(Rectangle){0,0,bubble.width,bubble.height},(Rectangle){q.x-s,q.y-s,2*s,2*s},
                       (Vector2){0},0,ColorAlpha(tint,.82f));
        if (s > 7) {
            DrawRing(q,s-2,s,0,360,48,tint);
            DrawRing(q,s-7,s-4,207,250,10,tint);
            DrawCircleV((Vector2){q.x-s*.34f,q.y-s*.74f},s*.09f,tint);
        }
    }
    float scale = (size*(1-in)+.69f*b.width*in)/fmaxf(tex.width,tex.height);
    float width = scale*tex.width, height = scale*tex.height;
    if (a.item == DROP_COINS) width *= .19f+.81f*fabsf(cosf(tilt*DEG2RAD));
    DrawTexturePro(tex,(Rectangle){0,0,tex.width,tex.height},(Rectangle){p.x,p.y,width,height},
                   (Vector2){width*.5f,height*.5f},a.item == DROP_COINS ? 0 : tilt,tint);
}

void draw_drops(const Game *g, const Art *art)
{
    if (g->mode != STORY) return;
    for (int i = 0; i < DROP_LIMIT; ++i) draw_drop(g,art,i);
}
