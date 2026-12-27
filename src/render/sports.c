/* The places of the Bikini Bottom Games (HEX-309): eight supplied models and three pictures.
 *
 * Each frame lays the finished pose of a model where the still picture of its kind
 * would be, upright and with clear edges like a loaded one. Nothing else has to know
 * that it moves. */
#include "render/sports.h"
#include "render/lighting.h"

#include <math.h>
#include <raymath.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>

enum { FINE = 3 }; // Picture pixels per pixel at 100% zoom
enum { PLACES = SWIMMING_POOL-CLIMBING_WALL+1 };

// In pixels at 100% zoom. The box is symmetrical around the middle of the lot and holds
// the whole loop with a clear rim. Its width and anchor are in the catalog.
static const struct {
    const char *name;
    int height;
    float scale;  // Pixels per unit of the model.
    Vector2 foot; // The model's point over the middle of the lot.
} models[PLACES] = {
    [CLIMBING_WALL-CLIMBING_WALL]    = {"climbing-wall",192,249,{-.018f,.034f}},
    [COLISEUM-CLIMBING_WALL]         = {"coliseum",233,164,{-.27f,.066f}},
    [TETHERBALL-CLIMBING_WALL]       = {"tetherball",158,253,{0,.157f}},
    [VOLLEYBALL_COURT-CLIMBING_WALL] = {"volleyball-court",203,166,{.004f,.354f}},
    [SPIN_CLASS-CLIMBING_WALL]       = {"spin-class",169,255,{-.085f,.385f}},
    [HALF_PIPE-CLIMBING_WALL]        = {"half-pipe",166,239,{.045f,.135f}},
    [DANCE_STUDIO-CLIMBING_WALL]     = {"dance-studio",202,219,{0,.03f}},
    [SWIMMING_POOL-CLIMBING_WALL]    = {"swimming-pool",192,217,{.012f,.15f}}
};

typedef struct {
    RigData rig;
    Texture2D skin[2], lamps[2]; // The second of each has its writing reversed, for the mirrored view.
    Image solid;                 // How opaque the sheet is, for clicks
} Place;

struct Sports {
    Place places[PLACES];
    RenderTexture2D stage; // One pose, in premultiplied colors.
    unsigned int easel;    // The framebuffer that takes each picture in turn.
    Shader paint, shine, finish;
    int lamp_sheet;
};

/* ---- what shines -------------------------------------------------------- */

// Areas on the sheet of parts, the later ones on top. A tube glows in its own color. A
// room is lit with everything in it, and the stands without the cups in front of them.
// Glass and openings show the warm light behind them.
typedef enum { NEON, ROOM, STANDS, WINDOW, GLASS, OPENING, DOORWAY } Shine;
enum { CORNERS = 20 };
#define BOX(x, y, w, h) {{x,y},{(x)+(w),y},{(x)+(w),(y)+(h)},{x,(y)+(h)}}
// The left and right edge upright, the other two sloping: x, y, width, height, rise.
#define LEAN(x, y, w, h, d) {{x,y},{(x)+(w),(y)+(d)},{(x)+(w),(y)+(h)+(d)},{x,(y)+(h)}}
static const struct {
    int kind;
    Shine shine;
    float strength;
    Vector2 area[CORNERS]; // Up to the first 0, 0
} lamps[] = {
    {DANCE_STUDIO,NEON,1,{{246,212},{250,196},{266,189},{266,177},{441,91},{441,172},{246,269}}}, // The notes
    {DANCE_STUDIO,NEON,1,{{236,277},{332,288},{500,205},{504,275},{332,361},{236,350}}}, // The awning
    {DANCE_STUDIO,NEON,1,LEAN(32,238,198,140,68)},      // The frame of the window
    {DANCE_STUDIO,WINDOW,1,LEAN(74,266,119,79,59)},
    {DANCE_STUDIO,GLASS,1,{{304,358},{332,362},{392,332},{392,390},{304,433}}},
    {DANCE_STUDIO,ROOM,1,BOX(8,66,40,112)},             // The two dancers
    {DANCE_STUDIO,ROOM,1,BOX(58,104,32,34)},
    {DANCE_STUDIO,ROOM,1,BOX(16,392,36,84)},
    {DANCE_STUDIO,ROOM,1,BOX(62,430,32,34)},
    {DANCE_STUDIO,ROOM,1,BOX(44,464,38,42)},
    {SPIN_CLASS,GLASS,1,{{363,376},{378,384},{430,360},{430,403},{363,437}}},
    {SPIN_CLASS,ROOM,.8f,{{47,226},{60,215},{188,158},{212,156},{268,181},{240,217},{221,235},{185,261}, // The label
                          {172,281},{170,293},{160,298},{131,284},{121,264},{108,263},{88,264},{50,245}}},
    {SPIN_CLASS,ROOM,.8f,{{342,217},{400,245},{450,269},{460,279},{455,289},{310,361},{298,363},{280,358}, // The gym
                          {204,318},{230,306},{262,289},{290,269},{312,252},{331,231}}},
    {SPIN_CLASS,ROOM,.9f,BOX(384,140,126,82)},          // Riders, arms, legs, a bike and a wheel
    {SPIN_CLASS,ROOM,.9f,BOX(402,458,96,38)},
    {SPIN_CLASS,ROOM,.9f,BOX(366,482,34,30)},
    {SPIN_CLASS,ROOM,.9f,BOX(28,408,72,74)},
    {SPIN_CLASS,ROOM,.9f,BOX(116,448,50,48)},
    {COLISEUM,OPENING,1,LEAN(100,304,22,36,8)},
    {COLISEUM,STANDS,.8f,{{115,130},{150,112},{200,100},{265,99},{315,108},{368,131},{372,150},{372,159},
                          {340,160},{313,169},{304,182},{306,219},{185,219},{187,182},{173,167},{140,160},
                          {112,161},{87,169},{88,161},{112,146}}},
    {COLISEUM,ROOM,.8f,{{176,121},{198,117},{221,160},{196,162}}},
    {COLISEUM,ROOM,.8f,{{267,160},{290,117},{312,121},{288,162}}},
    {COLISEUM,ROOM,.8f,{{174,169},{245,153},{314,169},{245,165}}},
    {COLISEUM,ROOM,.9f,BOX(290,358,222,152)},           // The crowd, clear of a cup and a statue
    {COLISEUM,ROOM,.9f,BOX(206,376,84,134)},
    {COLISEUM,ROOM,.9f,BOX(174,386,32,124)},
    {KARATE_DOJO,OPENING,1,LEAN(162,241,30,28,15)},     // Eight windows and two doorways
    {KARATE_DOJO,OPENING,1,LEAN(226,271,30,28,15)},
    {KARATE_DOJO,OPENING,1,LEAN(155,349,30,28,15)},
    {KARATE_DOJO,OPENING,1,LEAN(220,380,30,28,15)},
    {KARATE_DOJO,OPENING,1,LEAN(294.5f,286,30,28,-15)},
    {KARATE_DOJO,OPENING,1,LEAN(358,256,30,28,-15)},
    {KARATE_DOJO,OPENING,1,LEAN(300,395,30,28,-15)},
    {KARATE_DOJO,OPENING,1,LEAN(365,364.5f,30,28,-15.5f)},
    {KARATE_DOJO,DOORWAY,1,{{177,480},{218,502},{213,536},{177,519}}},
    {KARATE_DOJO,DOORWAY,1,{{333,503},{375,482},{374,518},{338,537}}},
    {FULL_OF_HEALTH,GLASS,1,LEAN(104,416,76,68,38)},    // The window, and the doors below the awning
    {FULL_OF_HEALTH,GLASS,1,{{299,482},{341,500},{407,467},{407,530},{299,582}}},
    {GILDED_TORCH,NEON,.45f,{{25,80},{8,92},{3,106},{12,121},{30,132},{52,138},{78,138},{102,131},{120,119},{126,104},{120,90},{109,80}}},
    {GILDED_TORCH,NEON,1,{{61,1},{73,2},{81,11},{90,14},{99,26},{107,42},{113,58},{115,74},{112,92},{104,105},
                          {92,114},{76,119},{58,119},{42,114},{29,105},{21,92},{21,76},{30,58},{50,37},{61,22}}}
};

static float smooth(float value)
{
    float t = fminf(1,fmaxf(0,value));
    return t*t*(3-2*t);
}

static Color shine_at(Color c, Shine shine)
{
    const Color shade = {214,142,74,255}, warm = {255,214,138,255}, lamplight = {255,246,226,255};
    const float top = fmaxf(c.r,fmaxf(c.g,c.b)), spread = top-fminf(c.r,fminf(c.g,c.b));
    const float glass = smooth((c.b-c.r-25.f)/30)*smooth((c.g/fmaxf(1,c.b)-.55f)/.12f);
    // Shadows and reflections on the glass stay visible in the light behind it.
    const Color pane = Fade(ColorLerp(ColorLerp(shade,warm,smooth((c.g-95.f)/55)),WHITE,
                                      .45f*smooth((c.g-160.f)/70)),.92f*glass);
    bool lit = true;
    switch (shine) {
    case NEON: return Fade(c,smooth((top-130)/60)*fmaxf(smooth((spread-60)/50),smooth((top-190)/40)));
    case GLASS: return pane;
    case WINDOW:
        if (glass > .5f) return pane;
        break;
    case DOORWAY: return Fade(ColorLerp(shade,warm,smooth((c.r-90.f)/90)),.9f);
    case OPENING: return Fade(warm,.92f*(1-smooth((c.r-c.b-18.f)/46))); // Up to the wooden frame
    case STANDS: // Blue seats inside a yellow wall
        lit = (c.r > 30 && c.r < 64 && c.g > 60 && c.g < 95 && c.b > 126 && c.b < 178) ||
              (c.g > c.b+20 && c.g > .8f*c.r);
        break;
    default: break;
    }
    return Fade(ColorTint(c,lamplight),lit ? 1 : 0);
}

Image sports_lamps(int kind, Image sheet)
{
    Image out = {0};
    for (size_t i = 0; i < sizeof lamps/sizeof *lamps; ++i) {
        if (lamps[i].kind != kind || !sheet.data) continue;
        if (!out.data) {
            out = ImageCopy(sheet);
            if (!out.data) return out;
            ImageFormat(&out,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            // The color stays for the filtering, also where it's clear.
            for (int j = 0; j < out.width*out.height; ++j) ((Color *)out.data)[j].a = 0;
        }
        const Vector2 *q = lamps[i].area;
        Vector2 low = q[0], high = q[0];
        int corners = 0;
        for (; corners < CORNERS && q[corners].x > 0; ++corners) {
            low = Vector2Min(low,q[corners]);
            high = Vector2Max(high,q[corners]);
        }
        for (int y = (int)low.y; y < high.y && y < out.height; ++y)
            for (int x = (int)low.x; x < high.x && x < out.width; ++x) {
                if (!CheckCollisionPointPoly((Vector2){x+.5f,y+.5f},q,corners)) continue;
                const Color c = GetImageColor(sheet,x,y);
                Color lit = shine_at(c,lamps[i].shine);
                lit.a = (unsigned char)(lit.a*lamps[i].strength*c.a/255);
                if (lit.a) ((Color *)out.data)[y*out.width+x] = lit;
            }
    }
    return out;
}

/* ---- drawing a pose ------------------------------------------------------ */

// White vertices draw the solid parts, black ones the rims and painted shadows.
static const char *const paint =
    "#version 330\n"
    "in vec2 fragTexCoord; in vec4 fragColor;\n"
    "uniform sampler2D texture0; out vec4 finalColor;\n"
    "void main(){ vec4 c=texture(texture0,fragTexCoord);"
    "if((c.a > .95) != (fragColor.r > .5) || c.a < .02) discard; finalColor=vec4(c.rgb*c.a,c.a); }\n";

// Only the light, but cut out by everything in front of it.
static const char *const shine =
    "#version 330\n"
    "in vec2 fragTexCoord;\n"
    "uniform sampler2D texture0, lamps; out vec4 finalColor;\n"
    "void main(){ if(texture(texture0,fragTexCoord).a < .5) discard;"
    "vec4 c=texture(lamps,fragTexCoord); finalColor=vec4(c.rgb*c.a,c.a); }\n";

// Straight colors again. Clear pixels take the color of what is nearest, from ever
// smaller copies of the pose, so that no zoom draws a dark rim around it.
static const char *const finish =
    "#version 330\n"
    "in vec2 fragTexCoord;\n"
    "uniform sampler2D texture0; out vec4 finalColor;\n"
    "void main(){ vec4 c=textureLod(texture0,fragTexCoord,0); float a=c.a;"
    "for(float l=1; c.a < .02 && l < 9; ++l) c=textureLod(texture0,fragTexCoord,l);"
    "finalColor=vec4(c.rgb/max(c.a,.001),a); }\n";

static void triangles(const RigData *r, const Vector3 *points, Texture2D skin, Color color)
{
    rlCheckRenderBatchLimit(3*r->triangles);
    rlSetTexture(skin.id);
    rlBegin(RL_TRIANGLES);
    rlColor4ub(color.r,color.g,color.b,color.a);
    for (int i = 0; i < 3*r->triangles; ++i) {
        const int j = r->indices[i];
        rlTexCoord2f(r->points[j].uv[0],r->points[j].uv[1]);
        rlVertex3f(points[j].x,points[j].y,points[j].z);
    }
    rlEnd();
    rlSetTexture(0);
}

static void stand(const RigData *r, int kind, int side, float frame, Vector3 *points)
{
    const float scale = FINE*models[kind-CLIMBING_WALL].scale, across = side ? -scale : scale;
    const Vector2 foot = models[kind-CLIMBING_WALL].foot;
    const Vector2 middle = {.5f*FINE*catalog[kind].width,FINE*catalog[kind].anchor*models[kind-CLIMBING_WALL].height};
    RigMatrix pose[48];
    rig_sample(r,0,frame,pose);
    for (int i = 0; i < r->vertices; ++i) {
        const RigVertex *v = &r->points[i];
        float p[3] = {0};
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 12; ++k) p[k/4] += pose[v->joints[j]].m[k/4][k%4]*v->local[j][k%4];
        points[i] = (Vector3){middle.x+across*(p[0]-foot.x),middle.y-scale*(p[1]-foot.y),-.5f+.09f*p[2]};
    }
}

static void begin_stage(const Sports *s, Shader shader)
{
    BeginTextureMode(s->stage);
    ClearBackground(BLANK);
    BeginShaderMode(shader);
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    rlDisableBackfaceCulling(); // Mirrored parts wind the other way.
}

static void end_stage(void)
{
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
    rlDisableDepthTest();
    rlEnableColorBlend();
    EndBlendMode();
    EndShaderMode();
    EndTextureMode();
}

static void stage_pose(const Sports *s, int kind, int side, float frame, bool lit)
{
    const Place *m = &s->places[kind-CLIMBING_WALL];
    static Vector3 points[2048];
    stand(&m->rig,kind,side,frame,points);
    begin_stage(s,lit ? s->shine : s->paint);
    rlEnableDepthTest();
    if (lit) {
        rlDisableColorBlend(); // What is in front also puts out the light.
        SetShaderValueTexture(s->shine,s->lamp_sheet,m->lamps[side]);
    }
    triangles(&m->rig,points,m->skin[side],WHITE);
    if (!lit) {
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        triangles(&m->rig,points,m->skin[side],BLACK);
    }
    end_stage();
}

static void hang(const Sports *s, Texture2D picture)
{
    Texture2D pose = s->stage.texture;
    const float w = picture.width, h = picture.height;
    GenTextureMipmaps(&pose);
    rlFramebufferAttach(s->easel,picture.id,RL_ATTACHMENT_COLOR_CHANNEL0,RL_ATTACHMENT_TEXTURE2D,0);
    BeginTextureMode((RenderTexture2D){.id=s->easel,.texture=picture});
    BeginShaderMode(s->finish);
    rlDisableColorBlend();
    // Render textures are upside down. Copied as it is, the pose comes out upright.
    DrawTexturePro(pose,(Rectangle){0,pose.height-h,w,h},(Rectangle){0,0,w,h},(Vector2){0},0,WHITE);
    EndShaderMode();
    rlEnableColorBlend();
    EndTextureMode();
    GenTextureMipmaps(&picture);
}

// Without writing the mirrored view shares the first picture. Its outline always does.
static void show(const Art *art, int kind, int side, float frame, bool night)
{
    const Sports *s = art->sports;
    const Texture2D picture = side ? art->reverse[kind] : art->objects[kind];
    const Texture2D light = side ? art->glass_reverse[kind] : art->glass[kind];
    if (!picture.id) return;
    stage_pose(s,kind,side,frame,false);
    hang(s,picture);
    if (!night || !light.id) return;
    stage_pose(s,kind,side,frame,true);
    hang(s,light);
}

/* ---- loading -------------------------------------------------------------- */

static Texture2D canvas(int kind)
{
    const int w = FINE*(int)catalog[kind].width, h = FINE*models[kind-CLIMBING_WALL].height;
    const int format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    Texture2D t = {rlLoadTexture(NULL,w,h,format,1),w,h,1,format};
    if (!t.id) return t;
    GenTextureMipmaps(&t);
    SetTextureFilter(t,TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(t,TEXTURE_WRAP_CLAMP);
    rlTextureParameters(t.id,RL_TEXTURE_MIPMAP_BIAS_RATIO,-50); // As sharp as the loaded sprites
    return t;
}

bool sports_init(Art *art)
{
    Sports *s = art->sports = calloc(1,sizeof *s);
    if (!s) return false;
    s->paint = LoadShaderFromMemory(NULL,paint);
    s->shine = LoadShaderFromMemory(NULL,shine);
    s->finish = LoadShaderFromMemory(NULL,finish);
    s->lamp_sheet = GetShaderLocation(s->shine,"lamps");
    s->easel = rlLoadFramebuffer();
    int w = 0, h = 0;
    for (int i = 0; i < PLACES; ++i) {
        if (!models[i].name) continue;
        w = (int)fmaxf(w,catalog[CLIMBING_WALL+i].width);
        h = models[i].height > h ? models[i].height : h;
    }
    s->stage = LoadRenderTexture(FINE*w,FINE*h);
    if (!IsRenderTextureValid(s->stage)) return false;
    GenTextureMipmaps(&s->stage.texture);
    SetTextureWrap(s->stage.texture,TEXTURE_WRAP_CLAMP);
    return s->easel && IsShaderValid(s->paint) && IsShaderValid(s->shine) && IsShaderValid(s->finish);
}

void sports_free(Art *art)
{
    Sports *s = art->sports;
    if (!s) return;
    for (int i = 0; i < PLACES; ++i) {
        rig_free(&s->places[i].rig);
        UnloadImage(s->places[i].solid);
        for (int side = 0; side < 2; ++side) {
            if (s->places[i].skin[side].id) UnloadTexture(s->places[i].skin[side]);
            if (s->places[i].lamps[side].id) UnloadTexture(s->places[i].lamps[side]);
        }
    }
    if (s->stage.id) UnloadRenderTexture(s->stage);
    if (s->easel) rlUnloadFramebuffer(s->easel);
    if (s->paint.id) UnloadShader(s->paint);
    if (s->shine.id) UnloadShader(s->shine);
    if (s->finish.id) UnloadShader(s->finish);
    free(s);
    art->sports = NULL;
}

static bool dress(Place *m, int kind, int side, Image sheet)
{
    m->skin[side] = LoadTextureFromImage(sheet);
    SetTextureFilter(m->skin[side],TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(m->skin[side],TEXTURE_WRAP_CLAMP);
    Image lit = sports_lamps(kind,sheet);
    if (lit.data) {
        m->lamps[side] = LoadTextureFromImage(lit);
        SetTextureFilter(m->lamps[side],TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(m->lamps[side],TEXTURE_WRAP_CLAMP);
        UnloadImage(lit);
        if (!IsTextureValid(m->lamps[side])) return false;
    }
    return IsTextureValid(m->skin[side]);
}

bool sports_add(Art *art, int kind, Image sheet, Image reverse)
{
    const Sports *s = art->sports;
    if (!s || !s->easel || !s->stage.id || !sports_model(kind) || !sheet.data) return false;
    Place *m = &art->sports->places[kind-CLIMBING_WALL];
    char path[1024];
    snprintf(path,sizeof path,"%sassets/desktop/rigs/%s.rig",GetApplicationDirectory(),models[kind-CLIMBING_WALL].name);
    if (!rig_load(&m->rig,path)) {
        TraceLog(LOG_WARNING,"Missing or invalid model of a sports place: %s",path);
        return false;
    }
    m->solid = ImageFromChannel(sheet,3);
    if (!m->solid.data || !dress(m,kind,0,sheet) || !(art->objects[kind] = canvas(kind)).id) return false;
    if (m->lamps[0].id && !(art->glass[kind] = canvas(kind)).id) return false;
    if (reverse.data) {
        // Only the writing has to differ. The model itself is mirrored when it's posed.
        Image written = ImageCopy(reverse); // Flipping gives an image new memory.
        ImageFlipHorizontal(&written);
        const bool ok = written.data && dress(m,kind,1,written);
        UnloadImage(written);
        if (!ok || !(art->reverse[kind] = canvas(kind)).id) return false;
        if (m->lamps[1].id && !(art->glass_reverse[kind] = canvas(kind)).id) return false;
    }
    // Menus may show a place that never came into view.
    for (int side = 0; side < 2; ++side) show(art,kind,side,0,true);
    art->masks[kind] = LoadImageFromTexture(art->objects[kind]);
    return art->masks[kind].data != NULL;
}

/* ---- every frame ----------------------------------------------------------- */

static float moment(const Game *g, const RigData *r)
{
    return (float)(g->clock.ticks%r->clips[0].count+g->clock.remainder);
}

bool sports_hit(const Game *g, const Art *art, int kind, int facing, Rectangle box, Vector2 point)
{
    if (!art->sports) return true; // The whole box, as for any other kind without its picture.
    const Place *m = &art->sports->places[kind-CLIMBING_WALL];
    const RigData *r = &m->rig;
    static Vector3 points[2048];
    stand(r,kind,facing & 1,moment(g,r),points);
    const Vector3 at = {(point.x-box.x)/box.width*FINE*catalog[kind].width,
                        (point.y-box.y)/box.height*FINE*models[kind-CLIMBING_WALL].height,0};
    for (int i = 0; i < 3*r->triangles; i += 3) {
        Vector3 q[3], w;
        for (int j = 0; j < 3; ++j) {
            q[j] = points[r->indices[i+j]];
            q[j].z = 0;
        }
        w = Vector3Barycenter(at,q[0],q[1],q[2]);
        if (!(w.x >= 0 && w.y >= 0 && w.z >= 0)) continue;
        const float *a = r->points[r->indices[i]].uv, *b = r->points[r->indices[i+1]].uv;
        const float *c = r->points[r->indices[i+2]].uv;
        const int x = (int)((w.x*a[0]+w.y*b[0]+w.z*c[0])*m->solid.width);
        const int y = (int)((w.x*a[1]+w.y*b[1]+w.z*c[1])*m->solid.height);
        if (x < 0 || y < 0 || x >= m->solid.width || y >= m->solid.height) continue;
        if (((const unsigned char *)m->solid.data)[y*m->solid.width+x] >= 48) return true;
    }
    return false;
}

static bool visible(const Game *g, const Art *art, Object o, int facing)
{
    return CheckCollisionRecs(object_box(g,art,o,facing),view_bounds());
}

void pose_sports(const Game *g, const Art *art)
{
    bool seen[PLACES][2] = {{false}};
    for (int i = 0; i < g->town.count; ++i) {
        const Object o = g->town.objects[i];
        const int facing = g->town.flipped[i] & 1;
        if (sports_model(o.kind) && visible(g,art,o,facing)) seen[o.kind-CLIMBING_WALL][facing] = true;
    }
    if (g->tool == PLACE && sports_model(g->preview.kind))
        seen[g->preview.kind-CLIMBING_WALL][g->preview_flipped & 1] = true;
    const bool night = night_amount(g->sky_ticks) > .08f;
    for (int kind = CLIMBING_WALL; kind <= SWIMMING_POOL; ++kind) {
        const bool *look = seen[kind-CLIMBING_WALL];
        if (!look[0] && !look[1]) continue;
        const float frame = moment(g,&art->sports->places[kind-CLIMBING_WALL].rig);
        show(art,kind,0,frame,night);
        if (look[1]) show(art,kind,1,frame,night);
    }
}
