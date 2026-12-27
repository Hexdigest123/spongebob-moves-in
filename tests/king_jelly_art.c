/* HEX-93: how King Jellyfish looks.
 *
 * His parts lie flat in the sheet. They are put together on a stage of their own first,
 * so that he can fade as a whole. y grows downward, and the middle of his lip is the
 * origin. */
#include "king_jelly_art.h"

#include <math.h>
#include <rlgl.h>

enum { STAGE_W = 300, STAGE_H = 332, STAGE_LIP = 186 };
#define TILT .24f // Seen a little from above: how far the front of a ring hangs below its middle.

const Rectangle king_parts[KING_PARTS] = {
    [PINK_BELL]={8,8,432,384}, [GLASS_BELL]={448,8,420,396}, [PINK_ARM]={880,8,78,270},
    [GLASS_ARM]={968,8,48,336}, [PINK_SPOT]={880,288,72,72}, [GLASS_SPOT]={952,352,66,66},
    [PINK_SHINE]={1032,160,90,135}, [GLASS_SHINE]={1032,8,84,144}, [KEVIN_CROWN]={392,408,216,180},
    [NEPTUNE_CROWN]={192,408,192,168}, [GLASS_FRILL]={640,424,72,270}, [GLOW]={1032,303,96,96}, [STAR]={1000,424,128,128},
    [BONE]={8,506,36,96}, [BONE_HAND]={52,506,54,54}, [BONE_FOOT]={114,506,66,36}, [SOCKET]={52,568,51,57},
    [NOSE_HOLE]={111,550,27,27}, [TEETH]={8,633,102,39}, [RIBS]={193,584,90,108}, [FISH_SKULL]={8,680,132,96},
    [FISH_BONES]={291,584,93,126}
};

enum { KING_ARMS = 9, KING_SPOTS = 13, RIM_STEP = 8 };
typedef struct {
    KingPart bell, arm, spot, shine, crown;
    Vector2 bell_at, shine_at; // Top left corner of the flat cell, from the top of the dome.
    float height, rim[16];     // Half the dome's width, every eight units down.
    int arms;
    float ring, tuck, sway, waves, drag;
    float length[KING_ARMS];
    float frill;               // Length of the two arms of the mouth in the middle, if he has any.
    Vector2 crown_foot;        // In the crown's cell.
    float crown_y, crown_tilt;
    struct { float angle, y, r; } spots[KING_SPOTS]; // Degrees around the dome, front at zero.
    Color light, mark;         // His own glow, and the light inside his spots.
    bool clear;
} KingBuild;

static const KingBuild king_builds[KING_LOOKS] = {
    [PINK_KING] = {
        PINK_BELL,PINK_ARM,PINK_SPOT,PINK_SHINE,KEVIN_CROWN,{-72,-8},{11,9},96,
        {0.0f,33.4f,44.5f,51.4f,55.8f,58.5f,59.8f,59.9f,57.0f,66.2f,68.0f,68.0f,68.0f,68.0f,68.0f,68.0f},
        7,46,24,10,6.8f,.24f,{98,84,76,72,76,84,94},0,{36,58.6f},9,5,
        {{-12,25,12.5f},{17,47,13.5f},{-34,49,8},{-68,27,10},{57,23,10},{68,52,9},{102,42,13},{136,24,11},
         {168,48,13},{-160,26,12},{-126,46,13},{-94,54,8},{38,72,5}},
        {255,110,190,255},{255,222,120,255},false
    },
    [GLASS_KING] = {
        GLASS_BELL,GLASS_ARM,GLASS_SPOT,GLASS_SHINE,NEPTUNE_CROWN,{-70,-4},{0,14},113,
        {0.0f,20.8f,26.3f,29.0f,30.7f,32.2f,33.8f,35.6f,37.7f,40.4f,44.7f,53.5f,59.4f,60.0f,60.0f,60.0f},
        8,40,20,10,5.8f,.32f,{112,98,86,80,80,86,98,110},88,{32,55},24,-5,
        {{-30,38,6.5f},{40,46,6},{84,34,7},{130,40,7},{178,36,7},{-128,40,7},{-80,36,7},{30,82,7},
         {-36,80,7.5f},{88,82,7},{145,80,7.5f},{-150,82,7.5f},{-94,80,7}},
        {178,120,255,255},{255,120,215,255},true
    }
};

bool king_load(KingArt *k, const char *path)
{
    // Premultiplied colors filter and stack without dark fringes, also on the stage.
    Image image = LoadImage(path);
    if (!image.data) return false;
    ImageAlphaPremultiply(&image);
    k->sheet = LoadTextureFromImage(image);
    UnloadImage(image);
    GenTextureMipmaps(&k->sheet);
    SetTextureFilter(k->sheet,TEXTURE_FILTER_TRILINEAR);
    k->stage = LoadRenderTexture(STAGE_W*UNIT,STAGE_H*UNIT);
    SetTextureFilter(k->stage.texture,TEXTURE_FILTER_BILINEAR);
    return IsTextureValid(k->sheet) && IsRenderTextureValid(k->stage);
}

void king_unload(KingArt *k)
{
    UnloadTexture(k->sheet);
    UnloadRenderTexture(k->stage);
}

static float smoothed(float t)
{
    t = fminf(1,fmaxf(0,t));
    return t*t*(3-2*t);
}

KingPose king_pose(const KingFlight *k, float alpha, float seconds, float night)
{
    KingPose p = {.pulse=k->phase,.turn=k->turn,.lean=k->lean,.night=night,.seconds=seconds};
    p.drift = (Vector2){(k->speed.x-k->speed.y)*32,(k->speed.x+k->speed.y)*16};
    float t = k->ticks+alpha;
    if (k->state == KING_WINDUP) p.charge = smoothed(t/(WINDUP_TICKS-5));
    if (k->state == KING_STRIKE) p.snap = 1-smoothed(t/BOLT_TICKS);
    return p;
}

/* ---- the dome ------------------------------------------------------------ */

static float rim_at(const KingBuild *b, float y)
{
    float at = fminf(14,fmaxf(0,y/RIM_STEP));
    int i = (int)at;
    return b->rim[i]+(b->rim[i+1]-b->rim[i])*(at-i);
}

// The squeeze starts at the crown and runs down to the lip, which gives way most.
static Vector2 bend(const KingBuild *b, const KingPose *p, float x, float y)
{
    float u = y/b->height, tight = king_squeeze(p->pulse-1.2f*u);
    float wide = 1+u*u*(.10f-.27f*tight)+p->charge*(.10f-.16f*u)-p->snap*.10f*u;
    float tall = 1+.12f*king_squeeze(p->pulse-.4f)-.06f*p->charge+.10f*p->snap;
    return (Vector2){x*wide,(y-b->height)*tall};
}

static void corner(Rectangle r, float u, float v, Vector2 p)
{
    rlTexCoord2f((r.x+u*r.width)/KING_SHEET_W,(r.y+v*r.height)/KING_SHEET_H);
    rlVertex2f(p.x,p.y);
}

static void draw_bell(const KingBuild *b, const KingPose *p, KingPart part, Vector2 at, Color tint)
{
    enum { ROWS = 12, COLUMNS = 6 };
    Rectangle r = king_parts[part];
    rlColor4ub(tint.r,tint.g,tint.b,tint.a);
    for (int i = 0; i < ROWS; ++i)
        for (int j = 0; j < COLUMNS; ++j) {
            static const int corners[4][2] = {{0,0},{0,1},{1,1},{1,0}};
            for (int k = 0; k < 4; ++k) {
                float u = (j+corners[k][0])/(float)COLUMNS, v = (i+corners[k][1])/(float)ROWS;
                corner(r,u,v,bend(b,p,at.x+u*r.width/UNIT,at.y+v*r.height/UNIT));
            }
        }
}

// Lay a round spot onto the dome, foreshortened by the way it faces.
static bool draw_spot(const KingBuild *b, const KingPose *p, int i, bool front, Color tint)
{
    float angle = (b->spots[i].angle+p->turn)*DEG2RAD, y = b->spots[i].y, r = b->spots[i].r;
    float s = sinf(angle), c = cosf(angle), wide = rim_at(b,y);
    float slope = (rim_at(b,y+4)-rim_at(b,y-4))/8, l = sqrtf(1+slope*slope);
    if ((c*.97f+TILT*slope/l > 0) != front) return false;
    Vector2 across = {c*r,-TILT*s*r}, down = {slope*s*r/l,(1+TILT*slope*c)*r/l};
    // A spot is 20 across in the sheet, with a margin around it.
    Rectangle cell = king_parts[b->spot];
    float m = cell.width/UNIT/20;
    rlColor4ub(tint.r,tint.g,tint.b,tint.a);
    static const float corners[4][2] = {{-1,-1},{-1,1},{1,1},{1,-1}};
    for (int k = 0; k < 4; ++k) {
        float u = corners[k][0], v = corners[k][1];
        corner(cell,.5f+.5f*u,.5f+.5f*v,bend(b,p,wide*s+m*(u*across.x+v*down.x),
                                            y+TILT*wide*c+m*(u*across.y+v*down.y)));
    }
    return true;
}

/* ---- arms ------------------------------------------------------- */

// After the tentacles come the two arms of the mouth, on a small ring of their own.
static float arm_angle(const KingBuild *b, const KingPose *p, int i)
{
    if (i >= b->arms) return (180.f*(i-b->arms)+p->turn*.8f+75)*DEG2RAD;
    return (360.f*i/b->arms+p->turn*.8f+12)*DEG2RAD;
}

static Vector2 arm_point(const KingBuild *b, const KingPose *p, int i, float t)
{
    float angle = arm_angle(b,p,i), s = sinf(angle), c = cosf(angle);
    float open = 1-king_squeeze(p->pulse-1.6f), late = 1-king_squeeze(p->pulse-2.6f);
    bool frill = i >= b->arms;
    float ring = (frill ? 11 : b->ring)*(.90f+.15f*open), length = (frill ? b->frill : b->length[i])*(1.08f-.13f*late);
    // Waves run down to the tips. Each arm has its own beat.
    float wave = sinf(p->seconds*2.3f+i*2.4f-t*b->waves)+.16f*sinf(p->seconds*3.7f+i*1.3f-t*8);
    Vector2 q = {ring*s+(9*s*late+b->sway*wave)*powf(t,.85f),TILT*ring*c-b->tuck+length*t};
    q.x -= p->drift.x*b->drag*powf(t,1.4f);
    q.y -= (fabsf(p->drift.x)*.05f+p->drift.y*.12f)*t*t;
    if (p->charge > 0) {
        // Drawn up and together, and shaking with it.
        float shake = 1.8f*sinf(p->seconds*61+i*2.1f)*t;
        q.x += (ring*s*(1-.75f*t)+shake-q.x)*p->charge*.85f;
        q.y -= length*t*.30f*p->charge;
    }
    if (p->snap > 0) {
        q.x += (ring*s*(1-.55f*t)-q.x)*p->snap;
        q.y += length*t*.16f*p->snap;
    }
    return q;
}

static void draw_arm(const KingBuild *b, const KingPose *p, int i, Color tint)
{
    enum { STEPS = 40 };
    Rectangle r = king_parts[i < b->arms ? b->arm : GLASS_FRILL];
    // Leave the empty margin of the cell out. A strip that is too wide folds up where it bends.
    float in = i < b->arms ? .13f : 0, half = r.width/UNIT*(.5f-in);
    Vector2 left = {0}, right = {0};
    rlColor4ub(tint.r,tint.g,tint.b,tint.a);
    for (int k = 0; k <= STEPS; ++k) {
        float t = k/(float)STEPS;
        Vector2 at = arm_point(b,p,i,t), up = arm_point(b,p,i,fmaxf(0,t-.04f)), down = arm_point(b,p,i,t+.04f);
        float l = fmaxf(.01f,hypotf(down.x-up.x,down.y-up.y))/half;
        Vector2 side = {(down.y-up.y)/l,(up.x-down.x)/l};
        Vector2 a = {at.x-side.x,at.y-side.y}, c = {at.x+side.x,at.y+side.y};
        if (k) {
            corner(r,in,t-1.f/STEPS,left);
            corner(r,in,t,a);
            corner(r,1-in,t,c);
            corner(r,1-in,t-1.f/STEPS,right);
        }
        left = a;
        right = c;
    }
}

/* ---- all together -------------------------------------------------------- */

static void draw_king_crown(const KingBuild *b, const KingPose *p)
{
    Rectangle r = king_parts[b->crown];
    Vector2 at = bend(b,p,0,b->crown_y);
    // It sits loosely and tips a moment after each squeeze.
    float tilt = b->crown_tilt+2.6f*sinf(p->pulse-1.9f)-.35f*p->lean;
    rlPushMatrix();
    rlTranslatef(at.x,at.y,0);
    rlRotatef(tilt,0,0,1);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    float x = -b->crown_foot.x, y = -b->crown_foot.y, w = r.width/UNIT, h = r.height/UNIT;
    corner(r,0,0,(Vector2){x,y});
    corner(r,0,1,(Vector2){x,y+h});
    corner(r,1,1,(Vector2){x+w,y+h});
    corner(r,1,0,(Vector2){x+w,y});
    rlEnd();
    rlPopMatrix();
}

static void draw_king_arms(const KingBuild *b, const KingPose *p, Color light)
{
    // From the far side of the ring to the near one, with the mouth in the middle.
    bool done[KING_ARMS] = {false}, mouth = b->frill <= 0;
    for (int n = 0; n < b->arms; ++n) {
        int next = -1;
        float far = 2;
        for (int i = 0; i < b->arms; ++i) {
            float c = cosf(arm_angle(b,p,i));
            if (!done[i] && c < far) {
                far = c;
                next = i;
            }
        }
        done[next] = true;
        for (int i = 0; i < 2 && !mouth && far > 0; ++i) draw_arm(b,p,b->arms+i,ColorTint((Color){225,225,225,225},light));
        mouth |= far > 0;
        draw_arm(b,p,next,ColorTint(ColorLerp((Color){172,150,196,255},WHITE,smoothed(.62f+far)),light));
    }
}

// Light over a spot. Without alpha it only adds, so it can share the batch.
static void light_spot(const KingBuild *b, const KingPose *p, int i, Color color, float size, float power)
{
    Rectangle r = king_parts[GLOW];
    float angle = (b->spots[i].angle+p->turn)*DEG2RAD, y = b->spots[i].y, wide = rim_at(b,y);
    if (cosf(angle) < 0 || power < .01f) return;
    Vector2 at = bend(b,p,wide*sinf(angle),y+TILT*wide*cosf(angle));
    float ry = b->spots[i].r*size, rx = ry*(.35f+.65f*cosf(angle));
    rlColor4ub((unsigned char)(color.r*power),(unsigned char)(color.g*power),(unsigned char)(color.b*power),0);
    corner(r,0,0,(Vector2){at.x-rx,at.y-ry});
    corner(r,0,1,(Vector2){at.x-rx,at.y+ry});
    corner(r,1,1,(Vector2){at.x+rx,at.y+ry});
    corner(r,1,0,(Vector2){at.x+rx,at.y-ry});
}

// First the halos on the skin, then, once the spots are drawn, the light inside them.
static void light_king(const KingBuild *b, const KingPose *p, bool inside)
{
    for (int i = 0; i < KING_SPOTS; ++i) {
        // At night a wave of light runs down the dome with every beat. Drawing
        // breath for a zap, the spots come on one after another and stay on.
        float beat = king_squeeze(p->pulse-.5f-1.5f*b->spots[i].y/b->height);
        float on = smoothed(p->charge*KING_SPOTS*1.15f-(i*5)%KING_SPOTS);
        float lamp = p->night*(.55f+.45f*beat)*(1-on), spark = fmaxf(on,p->snap)*(.85f+.15f*sinf(p->seconds*47+i));
        light_spot(b,p,i,inside ? b->mark : b->light,inside ? 1.2f : 2.7f,inside ? lamp : .5f*lamp);
        light_spot(b,p,i,(Color){150,246,255,255},inside ? 1.3f : 2.4f,inside ? spark : .8f*spark);
    }
}

void pose_king(const KingArt *k, KingLook look, const KingPose *p)
{
    const KingBuild *b = &king_builds[look];
    // A little darker at night, so that the spots stand out. He still outshines the town.
    Color light = ColorLerp(WHITE,(Color){204,176,222,255},p->night);
    BeginTextureMode(k->stage);
    ClearBackground(BLANK);
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    rlDisableBackfaceCulling();
    rlPushMatrix();
    rlTranslatef(STAGE_W*UNIT*.5f,STAGE_LIP*UNIT,0);
    rlRotatef(p->lean,0,0,1);
    rlScalef(UNIT,UNIT,1);
    rlSetTexture(k->sheet.id);
    rlBegin(RL_QUADS);
    draw_king_arms(b,p,light);
    if (b->clear)
        for (int i = 0; i < KING_SPOTS; ++i) draw_spot(b,p,i,false,(Color){120,120,120,120});
    draw_bell(b,p,b->bell,b->bell_at,light);
    light_king(b,p,false);
    for (int i = 0; i < KING_SPOTS; ++i) draw_spot(b,p,i,true,WHITE);
    light_king(b,p,true);
    draw_bell(b,p,b->shine,b->shine_at,WHITE);
    rlEnd();
    rlSetTexture(k->sheet.id);
    draw_king_crown(b,p);
    rlSetTexture(0);
    rlPopMatrix();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    EndBlendMode();
    EndTextureMode();
}

void draw_king(const KingArt *k, const Art *art, const KingPose *p, Vector2 at, float zoom, float opacity)
{
    Texture2D t = k->stage.texture;
    Rectangle src = {0,0,t.width,-t.height};
    Rectangle dst = {at.x-STAGE_W*.5f*zoom,at.y-STAGE_LIP*zoom,STAGE_W*zoom,STAGE_H*zoom};
    BeginShaderMode(art->cast->resolve); // Several samples per pixel, as for the residents.
    DrawTexturePro(t,src,dst,(Vector2){0},0,Fade(WHITE,opacity));
    float glare = .16f*p->night+.22f*p->charge+.45f*p->snap;
    if (glare > .01f) {
        // His own light on top of his colors.
        BeginBlendMode(BLEND_ADDITIVE);
        DrawTexturePro(t,src,dst,(Vector2){0},0,Fade(WHITE,glare*opacity));
        EndBlendMode();
    }
    EndShaderMode();
}

Vector2 king_tip(KingLook look, const KingPose *p, int arm)
{
    const KingBuild *b = &king_builds[look];
    Vector2 q = arm_point(b,p,arm%b->arms,.97f);
    float c = cosf(p->lean*DEG2RAD), s = sinf(p->lean*DEG2RAD);
    return (Vector2){c*q.x-s*q.y,s*q.x+c*q.y};
}

int king_near_arm(KingLook look, const KingPose *p, int side)
{
    const KingBuild *b = &king_builds[look];
    int best = 0;
    float most = -9;
    for (int i = 0; i < b->arms; ++i) {
        float angle = arm_angle(b,p,i), score = side*sinf(angle)+.7f*cosf(angle);
        if (score > most) {
            most = score;
            best = i;
        }
    }
    return best;
}

/* ---- light --------------------------------------------------------------- */

void begin_glow(void)
{
    rlSetBlendFactors(RL_ONE_MINUS_DST_COLOR,RL_ONE,RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM);
}

void glow_at(const Art *art, Vector2 at, float rx, float ry, Color color, float power)
{
    Texture2D t = art->spill;
    if (power <= .004f) return;
    DrawTexturePro(t,(Rectangle){0,0,t.width,t.height},(Rectangle){at.x-rx,at.y-ry,2*rx,2*ry},
                   (Vector2){0},0,ColorLerp(BLANK,color,fminf(1,power)));
}

void king_shadow(const Art *art, Vector2 ground, float zoom, float strength)
{
    Texture2D t = art->spill;
    Rectangle src = {0,0,t.width,t.height};
    for (int i = 0; i < 2; ++i) {
        float rx = (i ? 62 : 86)*zoom, ry = rx*.48f;
        DrawTexturePro(t,src,(Rectangle){ground.x-rx,ground.y-ry,2*rx,2*ry},(Vector2){0},0,
                       (Color){6,20,48,(unsigned char)(255*.34f*strength)});
    }
}

void king_light(const Art *art, KingLook look, const KingPose *p, Vector2 ground, Vector2 lip, float zoom, float opacity)
{
    Color light = king_builds[look].light, spark = {120,240,255,255};
    float beat = (.82f+.18f*king_squeeze(p->pulse))*p->night*opacity;
    float zap = fminf(1,.55f*p->charge+p->snap)*opacity*(.45f+.55f*p->night);
    begin_glow();
    glow_at(art,ground,190*zoom,104*zoom,light,.34f*beat);
    glow_at(art,(Vector2){lip.x,lip.y-46*zoom},140*zoom,136*zoom,light,.95f*beat);
    glow_at(art,(Vector2){lip.x,lip.y-20*zoom},170*zoom,165*zoom,spark,.85f*zap);
    EndBlendMode();
}

/* ---- parts and bolts ----------------------------------------------------- */

void draw_part(const KingArt *k, KingPart part, Vector2 at, Vector2 pivot, Vector2 scale, float angle, Color tint)
{
    Rectangle r = king_parts[part];
    float w = r.width/UNIT, h = r.height/UNIT;
    rlPushMatrix();
    rlTranslatef(at.x,at.y,0);
    rlRotatef(angle,0,0,1);
    rlScalef(scale.x,scale.y,1);
    rlTranslatef(-pivot.x,-pivot.y,0);
    rlSetTexture(k->sheet.id);
    rlBegin(RL_QUADS);
    rlColor4ub(tint.r,tint.g,tint.b,tint.a);
    corner(r,0,0,(Vector2){0,0});
    corner(r,0,1,(Vector2){0,h});
    corner(r,1,1,(Vector2){w,h});
    corner(r,1,0,(Vector2){w,0});
    rlEnd();
    rlSetTexture(0);
    rlPopMatrix();
}

static float roll(unsigned *seed)
{
    *seed = *seed*1664525u+1013904223u;
    return ((*seed>>16)&1023)/1023.f;
}

// A closed zigzag, wide where it turns. Every second corner juts out into a barb.
static void zigzag(const Vector2 *spine, const float *half, int count, float grow, Color color)
{
    Vector2 left[16], right[16];
    for (int i = 0; i < count; ++i) {
        Vector2 a = spine[i ? i-1 : 0], b = spine[i < count-1 ? i+1 : i];
        float l = fmaxf(.01f,hypotf(b.x-a.x,b.y-a.y)), h = half[i]+grow;
        Vector2 n = {-(b.y-a.y)/l*h,(b.x-a.x)/l*h};
        left[i] = (Vector2){spine[i].x+n.x,spine[i].y+n.y};
        right[i] = (Vector2){spine[i].x-n.x,spine[i].y-n.y};
    }
    rlBegin(RL_TRIANGLES);
    rlColor4ub(color.r,color.g,color.b,color.a);
    for (int i = 0; i+1 < count; ++i) {
        const Vector2 quad[6] = {left[i],right[i],right[i+1],left[i],right[i+1],left[i+1]};
        for (int j = 0; j < 6; ++j) rlVertex2f(quad[j].x,quad[j].y);
    }
    rlEnd();
    for (int i = 0; i < count; ++i) DrawCircleV(spine[i],fmaxf(.4f,half[i]*.8f+grow),color);
}

void draw_bolt(Vector2 from, Vector2 to, float width, unsigned seed)
{
    enum { CORNERS = 9 };
    float dx = to.x-from.x, dy = to.y-from.y, l = fmaxf(1,hypotf(dx,dy));
    Vector2 along = {dx/l,dy/l}, across = {-dy/l,dx/l}, spine[CORNERS], barb[3][4];
    float half[CORNERS], thin[3][4];
    int barbs = 0;
    for (int i = 0; i < CORNERS; ++i) {
        float t = i/(CORNERS-1.f), side = i%2 ? 1 : -1;
        // It jumps from side to side and slips back a little, like the supplied ones.
        float off = i && i < CORNERS-1 ? side*l*(.035f+.055f*roll(&seed)) : 0;
        float slip = i && i < CORNERS-1 ? (i%2 ? .045f : -.03f)*l : 0;
        spine[i] = (Vector2){from.x+along.x*(l*t+slip)+across.x*off,from.y+along.y*(l*t+slip)+across.y*off};
        half[i] = i == CORNERS-1 ? .1f*width : width*(.36f+.3f*roll(&seed))*(1.15f-.45f*t);
        if (i > 1 && i < CORNERS-2 && i%2 && barbs < 3) {
            float reach = l*(.09f+.07f*roll(&seed));
            for (int j = 0; j < 4; ++j) {
                float u = j/3.f, kink = j == 1 ? .035f*l : j == 2 ? -.01f*l : 0;
                barb[barbs][j] = (Vector2){spine[i].x+across.x*(reach*u*side)+along.x*(reach*u*.9f+kink),
                                           spine[i].y+across.y*(reach*u*side)+along.y*(reach*u*.9f+kink)};
                thin[barbs][j] = width*.30f*(1-u);
            }
            ++barbs;
        }
    }
    static const Color cyan = {24,226,240,255}, core = {236,255,255,255};
    rlDisableBackfaceCulling();
    for (int pass = 0; pass < 2; ++pass) {
        float grow = pass ? 0 : .42f*width;
        for (int i = 0; i < barbs; ++i) zigzag(barb[i],thin[i],4,grow*.8f,pass ? core : cyan);
        zigzag(spine,half,CORNERS,grow,pass ? core : cyan);
    }
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}
