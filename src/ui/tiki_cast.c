/* Music Grove: local coordinates are projected pixels from the island centre.
 * The two riverbanks have separate depths. Draw and pick in the same order. */
#include "ui/widgets.h"
#include "render/outfit_art.h"

#include <math.h>
#include <rlgl.h>
#include <stddef.h>

typedef struct { int singer, x, y, width, height; } Mark;
static const Mark marks[TIKI_COUNT] = {
    { 5,-152,-78,55, 96}, { 8,-101,-70,60,101}, { 1, -38,-89,67,116},
    { 3,  25,-82,56,101}, { 7, 82,-87,56, 97}, {11, 144,-54,72,107},
    { 9,-201,-28,54, 96}, {12,202,-14,59, 88},
    { 6,-318,193,56, 85}, { 0,-252,198,72, 92}, { 2,-181,164,66, 87},
    { 4, 171,155,68, 88}, {10, 239,193,62, 94}, {13,302,190,61, 81}
};

static void note(Vector2 p, float z, float age, Color color)
{
    p.y -= (10+42*age)*z;
    p.x += 13*sinf(age*5)*z;
    Color ink = ColorAlpha(color,sinf(age*PI));
    DrawEllipseV(p,5*z,3.8f*z,ink);
    Vector2 top = {p.x+4*z,p.y-15*z};
    DrawLineEx((Vector2){top.x,p.y},top,2.4f*z,ink);
    DrawLineEx(top,(Vector2){top.x+6*z,top.y+4*z},3*z,ink);
}

static bool singer_hit(const Ui *ui, Rectangle src, Rectangle dst, float degrees)
{
    Vector2 mouse = ui->game->pointer;
    float angle = degrees*DEG2RAD;
    float dx = mouse.x-dst.x, dy = mouse.y-dst.y;
    float u = .5f+(dx*cosf(angle)+dy*sinf(angle))/dst.width;
    float v = 1+(dy*cosf(angle)-dx*sinf(angle))/dst.height;
    if (u < 0 || u >= 1 || v < 0 || v >= 1) return false;
    Image mask = ui->art->tiki_masks;
    return mask.data && GetImageColor(mask,(int)(src.x+u*src.width),(int)(src.y+v*src.height)).a >= 32;
}

// Answer windows in the music-only cut, relative to the 1:40 scene cue.
// Each verse has its own pickup; a repeating two-bar timer drifts out of sync.
static bool response(float seconds)
{
    static const float phrases[][2] = {
        {4.84f,7.51f}, {8.64f,10.61f}, {12.71f,14.25f}, {16.65f,18.58f},
        {24.39f,26.29f}, {31.73f,33.63f}, {39.21f,41.07f}, {47.18f,48.65f},
        {61.86f,63.53f}, {69.34f,71.07f}, {76.78f,78.51f}, {91.79f,93.89f}
    };
    for (size_t i = 0; i < sizeof phrases/sizeof *phrases; ++i)
        if (seconds < phrases[i][1]) return seconds >= phrases[i][0];
    return false;
}

static void singer(Ui *ui, Mark m, Vector2 center, float z, float t, bool live, bool answer)
{
    const Game *g = ui->game;
    int id = m.singer;
    bool show = g->day.tiki.phase == TIKI_SING;
    float beat = t*(128.f/60);
    bool singing = t >= 1.96f && t < 94 &&
                   (answer ? id != 1 : id == 1 || (show && (id == 5 || id == 7)));
    float accent = .5f+.5f*sinf(beat*2*PI-id*.36f);
    float sway = sinf((show ? beat*PI : t*1.35f)+id*.68f);
    float angle = sway*(singing ? 6.5f : show ? 3.8f : 1.7f);
    bool blink = fmodf(t+id*1.73f,3.1f+.08f*id) < .14f;
    int pose = blink ? 1 : singing ? (accent > .40f ? 3 : 2) : 0;
    Texture2D tex = ui->art->tikis;
    float w = tex.width/4, h = tex.height/TIKI_COUNT;
    Rectangle src = {pose*w,id*h,w,h};
    float x = center.x+m.x*z, y = center.y+m.y*z;
    float scale = singing ? .95f+accent*.1f : 1;
    Rectangle dst = {x,y,m.width*z/scale,m.height*z*scale};
    bool hover = live && singer_hit(ui,src,dst,angle);
    if (hover) ui->act = (Action){ACT_TIKI_MEET,id};
    if (!ui->draw || !tex.id) return;
    DrawEllipseV((Vector2){x,y-3*z},m.width*.42f*z,7*z,(Color){112,57,38,86});
    if (hover) DrawEllipseV((Vector2){x,y-4*z},m.width*.46f*z,9*z,UI_HONEY);
    DrawTexturePro(tex,src,dst,(Vector2){dst.width/2,dst.height},angle,WHITE);
    if (show && singing && (id == 1 || id%3 == 2))
        note((Vector2){x,y-dst.height*.94f},z,fmodf(beat+id*.3f,1),id == 1 ? UI_HONEY : UI_CREAM);
}

static void arm(Vector2 shoulder, Vector2 elbow, Vector2 hand)
{
    for (int i = 0; i < 2; ++i) {
        float w = i ? 5 : 8;
        Color c = i ? (Color){165,211,197,255} : (Color){43,74,75,255};
        DrawLineEx(shoulder,elbow,w,c);
        DrawCircleV(elbow,w*.5f,c);
        DrawLineEx(elbow,hand,w,c);
        DrawCircleV(hand,w*.64f,c);
    }
}

void tiki_portrait(const Ui *ui, int who, Rectangle box)
{
    if (!ui->draw) return;
    if (who != SQUIDWARD) {
        ui_image(ui,ui_person(ui,who),box,WHITE,true);
        return;
    }
    // The rider's arms are articulated separately from his shirt. Rest
    // both hands on his hips when he's posing for the guest card.
    float z = fminf(box.width/80,box.height/112);
    rlPushMatrix();
    rlTranslatef(box.x+box.width*.5f,box.y+box.height*.5f,0);
    rlScalef(z,z,1);
    arm((Vector2){-19,34},(Vector2){-28,46},(Vector2){-13,49});
    arm((Vector2){19,34},(Vector2){28,46},(Vector2){13,49});
    rlPopMatrix();
    ui_image(ui,ui->art->paddler,box,WHITE,true);
}

// Draw in the boat's local frame. Both hands follow the shaft through
// the drive and the shorter, lifted recovery. Pivot the seated rider at
// the hips so the shirt stays tucked behind the moving rim.
static void paddle(const Art *art, float side, float turn, float stroke)
{
    float reach = cosf(stroke), dip = sinf(stroke);
    float lean = 6*reach;
    float width = side*art->canoe.width;
    float row = art->canoe.height/2;
    Rectangle hull = {0,0,180*turn,64};
    Vector2 keel = {90*turn,48};
    DrawTexturePro(art->canoe,(Rectangle){0,0,width,row},hull,keel,0,WHITE);
    float heading = side*(turn-.48f)/.52f;
    Vector2 hip = {-14*heading,-11};
    Texture2D rider = art->paddler;
    DrawTexturePro(rider,(Rectangle){0,0,side*rider.width,rider.height},
                   (Rectangle){hip.x,hip.y,76,106.4f},(Vector2){38,103},side*lean,WHITE);
    float neck = hip.x+side*.39f*lean;
    DrawTexturePro(art->canoe,(Rectangle){0,row,width,row},hull,keel,0,WHITE);

    Vector2 handle = {heading*(22+reach*3),-56+5*dip};
    Vector2 blade = {heading*(16+reach*34),15+10*dip};
    Vector2 grip = {handle.x*.66f+blade.x*.34f,handle.y*.66f+blade.y*.34f};
    Color ink = {93,48,34,255}, wood = {255,186,63,255};
    DrawLineEx(handle,blade,6,ink);
    DrawLineEx(handle,blade,3,wood);
    Vector2 mid = {blade.x*.8f+handle.x*.2f,blade.y*.8f+handle.y*.2f};
    DrawLineEx(mid,blade,13,ink);
    DrawLineEx(mid,blade,10,wood);
    DrawCircleV(blade,6.5f,ink);
    DrawCircleV(blade,4.7f,wood);
    arm((Vector2){neck+17*side,-27},(Vector2){neck+25*side,-26},handle);
    arm((Vector2){neck-16*side,-27},(Vector2){hip.x-20*side,-19},grip);
    if (dip > 0) {
        Vector2 splash = {blade.x,blade.y-3};
        DrawEllipseV(splash,13*dip,4*dip,(Color){78,216,218,233});
        DrawEllipseV(splash,10*dip,1.3f,WHITE);
    }
}

static void canoe(Ui *ui, Vector2 center, float z, float t)
{
    const Game *g = ui->game;
    const TikiTrip *trip = &g->day.tiki;
    // Trip phases may change at 20x or offline. Keep the same active-time
    // course all the way from arrival through the ready-to-collect phase.
    unsigned long long tick = g->clock.ticks;
    float progress = 1-(trip->ticks-g->clock.remainder)/TIKI_TRAVEL;
    if (trip->phase == TIKI_RETURN) {
        unsigned elapsed = TIKI_TRAVEL-trip->ticks;
        tick = tick > elapsed ? tick-elapsed : 0;
    }
    enum { LAP_SECONDS = 40 };
    float seconds = tick < g->canoe_launch ? 0 :
                    ((tick-g->canoe_launch)%(LAP_SECONDS*SIM_HZ)+
                     (trip->phase == TIKI_RETURN ? 0 : g->clock.remainder))/SIM_HZ;
    float phase = seconds*(2*PI/LAP_SECONDS)-PI/6;
    float x = 482*sinf(phase);
    float side = cosf(phase) < 0 ? -1 : 1;
    float turn = .48f+.52f*fminf(1,fabsf(cosf(phase))*4);
    // Come in from the left mouth at the same easy pace as the first bend.
    if (trip->phase == TIKI_ARRIVING) x = -461+220*progress;
    if (trip->phase == TIKI_RETURN) {
        float u = progress*progress*(3-2*progress);
        x += (side*710-x)*u;
        turn += (1-turn)*u;
    }
    float y = ticki_channel(x)+11;
    float slope = (ticki_channel(x+60)-ticki_channel(x-60))/120;
    // An integral number of strokes per music loop avoids a jerk at the seam.
    float stroke = t*PI*.75f;
    float angle = atanf(slope)*.7f+1.6f*DEG2RAD*cosf(stroke);
    if (ui->live && g->destination.mode == DEST_BROWSE) {
        float dx = (g->pointer.x-center.x)/z-x;
        float dy = (g->pointer.y-center.y)/z-y-2*sinf(stroke);
        float u = dx*cosf(angle)+dy*sinf(angle), v = dy*cosf(angle)-dx*sinf(angle);
        float hip = -14*side*(turn-.48f)/.52f;
        float head = hip+side*7*cosf(stroke);
        if ((fabsf(u-head) < 34 && v >= -114 && v < -83) ||
            (fabsf(u-head) < 24 && v >= -83 && v < -44) ||
            (fabsf(u-hip) < 22 && v >= -44 && v < -13) ||
            (fabsf(u) < 83*turn && v >= -31 && v < 6))
            ui->act = (Action){ACT_TIKI_PANEL,1};
    }
    if (!ui->draw) return;
    rlPushMatrix();
    rlTranslatef(center.x+x*z,center.y+y*z,0);
    rlScalef(z,z,1);
    DrawEllipseV((Vector2){0,5},68*turn,11,(Color){4,101,132,110});
    for (int i = 0; i < 16; ++i) {
        float u = fmodf(t*.75f+i*.1875f,1);
        float dx = -side*turn*(43+81*u);
        float dy = ticki_channel(x+dx)+11-y+(i%2 ? 1 : -1)*(6+u*13);
        DrawEllipseV((Vector2){dx,dy},(1-u)*16,1.8f,ColorAlpha(WHITE,(1-u)*.9f));
    }
    rlTranslatef(0,2*sinf(stroke),0);
    rlRotatef(angle*RAD2DEG,0,0,1);
    paddle(ui->art,side,turn,stroke);
    rlPopMatrix();
}

static void visitor(Ui *ui, Vector2 center, float z, float t)
{
    const TikiTrip *trip = &ui->game->day.tiki;
    if (trip->phase == TIKI_HOME) return;
    if (trip->visitor == SQUIDWARD) {
        canoe(ui,center,z,t);
        return;
    }
    if (!ui->draw) return;
    float x = 0, y = 115, rise = 0;
    bool left = false;
    if (trip->phase == TIKI_ARRIVING || trip->phase == TIKI_RETURN) {
        float u = trip->ticks/(float)TIKI_TRAVEL;
        left = trip->phase == TIKI_RETURN;
        if (left) u = 1-u;
        x = -27*sinf(PI*u);
        y += 166*u;
    } else if (trip->phase == TIKI_EXPLORE) {
        x = 33*sinf(t*.92f);
        left = cosf(t*.92f) < 0;
        y += 14*sinf(t*1.84f);
    } else if (trip->phase == TIKI_SING) {
        float beat = t*(128.f/60);
        x = 15*sinf(beat*PI);
        left = fmodf(beat,8) < 4;
        rise = 14*fabsf(sinf(PI*beat));
    }
    Vector2 p = {center.x+x*z,center.y+y*z};
    Rectangle box = {p.x-34*z,p.y-(85+rise)*z,68*z,85*z}, shape = resident_shape_facing(ui->game,SPONGEBOB,box,left);
    DrawEllipseV((Vector2){p.x+shape_shift(shape,box),p.y},(28-.48f*rise)*z*(shape.width/box.width),7*z,
                 (Color){84,46,27,85});
    draw_actor(ui->art,SPONGEBOB,box,left,WHITE);
}

void tiki_cast(Ui *ui, TownCamera camera, float after, float through)
{
    const Game *g = ui->game;
    Vector2 c = cell_screen(camera,6.5f,6.5f);
    float z = zoom_scale(camera.zoom);
    float t = tiki_seconds(g);
    bool live = ui->live && g->destination.mode == DEST_BROWSE;
    float x = (g->pointer.x-c.x)/z, y = (g->pointer.y-c.y)/z;
    if (live && after == -INFINITY && ui->act.type == ACT_DEST_TILE &&
        ((fabsf(x) <= 228 && y >= -123 && y < 145) ||
         (fabsf(x) <= 540 && fabsf(y-ticki_channel(x)) < 45)))
        ui->act = (Action){ACT_TIKI_PANEL,1};
    bool answer = response(t);
    for (int i = 0; i < TIKI_COUNT; ++i) {
        if (i == 8 && after < 115 && through >= 115) visitor(ui,c,z,t);
        if (marks[i].y > after && marks[i].y <= through)
            singer(ui,marks[i],c,z,t,live,answer);
    }
}
