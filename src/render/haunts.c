/* Rusty Rickets and his ghosts (HEX-304): supplied models with a sheet of
 * their own, as the rides have.
 *
 * They hover, so their clips run on the town's clock and not on the distance
 * covered. The street draws the ghosts see-through at any hour and Rusty only
 * at night, when the light pass adds the glow (src/render/lighting.c). */
#include "render/haunts.h"
#include "core/halloween.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>

// The Cyclops swings his arms 67 px to one side. Leave room for the aura there.
enum { WIDE = 176, TALL = 144, BASE = 120, SS = 3, COLS = 3 };
static const float unit = 10.8f; // Pixels per unit of the model, like SpongeBob's.

enum { IDLE, WALK, ANGRY, EAT, DRINK, ANGRY_WALK, CLIPS };
static const struct {
    const char *name;
    float width, height; // Of the body, without a raised spatula.
    const char *plate, *glass; // Cards of the right hand while eating and drinking.
    float lip[3]; // Middle of the mouth, in the space of the head.
} haunts[H_GUESTS] = {
    [HAUNT_RUSTY] = {"rusty",50,88,"BN_HANDR_PALM","BN_HANDR_SHAKE",{-.17f,-.64f,.31f}},
    [HAUNT_CASPER] = {"casper",46,67,"BN_HANDR_PALM","BN_HANDR_SHAKE",{-.11f,-.27f,-.15f}},
    [HAUNT_CYCLOPS] = {"cyclops",46,67,"BN_HANDR_OPEN","BN_HANDR_OPEN",{-.02f,-.13f,-.61f}},
    [HAUNT_GARGOYLE] = {"gargoyle",64,91,"BN_HANDR_PALM","BN_HANDR_SHAKE",{.03f,-.87f,-.15f}},
    [HAUNT_GODZILLA] = {"godzilla",64,89,"BN_HANDR_HANDOUT","BN_HANDR_FIST",{.06f,-.88f,-.82f}},
    [HAUNT_GOOBER] = {"goober",54,56,"BN_HANDR_PALM","BN_HANDR_SHAKE",{-.22f,-.11f,.03f}},
    [H_JENKINS_GUEST] = {"jenkins",40,67,"BN_HANDR_PALM","BN_HANDR_SHAKE",{0}},
    [H_ANGLER_GUEST] = {"angler",69,82,"BN_HANDR_PALM","BN_HANDR_SHAKE",{0}},
    [H_SLASHER_GUEST] = {"slasher",76,88,"BN_HANDR_NORMAL","BN_HANDR_NORMAL",{0}}
};

static float scale_of(HauntKind k) { return k < HAUNT_KINDS ? unit : k == H_JENKINS_GUEST ? 9.12f : 10.4f; }
static float floor_of(HauntKind k)
{
    return k == H_JENKINS_GUEST ? .02f : k == H_ANGLER_GUEST ? -.12f : k == H_SLASHER_GUEST ? -.15f : 0;
}

// Twelve soft samples of the silhouette around each point. The fourth mipmap
// still keeps the cells of the sheet apart. Some drivers add the bias to it.
static const char *const aura =
    "#version 330\n"
    "in vec2 fragTexCoord; in vec4 fragColor;\n"
    "uniform sampler2D texture0; out vec4 finalColor;\n"
    "void main(){ vec2 r=24./vec2(textureSize(texture0,0)); float a=0.;"
    "for(int i=0;i<12;++i){ float t=.5236*float(i); a+=textureLod(texture0,fragTexCoord+r*vec2(cos(t),sin(t)),4.).a; }"
    "a/=12.; finalColor=fragColor*(a*fragColor.a); }\n";

// A line of 2.5 px around the figure. Nothing inside, where it would shine through.
static const char *const outline =
    "#version 330\n"
    "in vec2 fragTexCoord; in vec4 fragColor;\n"
    "uniform sampler2D texture0; out vec4 finalColor;\n"
    "void main(){ vec2 r=7.5/vec2(textureSize(texture0,0)); float a=0.;"
    "for(int i=0;i<16;++i){ float t=.3927*float(i); a=max(a,textureLod(texture0,fragTexCoord+r*vec2(cos(t),sin(t)),1.).a); }"
    "finalColor=vec4(fragColor.rgb,fragColor.a*a*(1.-texture(texture0,fragTexCoord).a)); }\n";

bool haunts_init(Cast *cast)
{
    cast->haunt_aura = LoadShaderFromMemory(NULL,aura);
    cast->haunt_outline = LoadShaderFromMemory(NULL,outline);
    if (!IsShaderValid(cast->haunt_aura) || !IsShaderValid(cast->haunt_outline)) return false;
    for (int i = 0; i < H_GUESTS; ++i) {
        char path[1024];
        snprintf(path,sizeof path,"%sassets/desktop/rigs/%s.rig",GetApplicationDirectory(),haunts[i].name);
        RigData *r = &cast->haunts[i];
        bool ok = rig_load(r,path) && rig_joint(r,"BN_HEAD") >= 0 &&
                  rig_joint(r,haunts[i].plate) >= 0 && rig_joint(r,haunts[i].glass) >= 0;
        for (int c = 0; c < CLIPS; ++c)
            if (i != H_SLASHER_GUEST || c < ANGRY || c == ANGRY_WALK) ok = ok && r->clips[c].count;
        if (i >= HAUNT_KINDS) ok = ok && rig_joint(r,"BN_MOUTH_SLURP") >= 0;
        if (i == H_ANGLER_GUEST) ok = ok && rig_joint(r,"BN_ANTENNA") >= 0 && rig_joint(r,"BN_MOUTH_OPEN") >= 0;
        if (i == H_JENKINS_GUEST) ok = ok && rig_joint(r,"BN_MOUTH_YELL") >= 0;
        if (i == H_SLASHER_GUEST)
            ok = ok && rig_joint(r,"BN_MOUTH_FROWN") >= 0 && rig_joint(r,"BN_MOUTH_YELL") >= 0 &&
                 rig_joint(r,"BN_MOUTH_CHEW") >= 0 && rig_joint(r,"BN_MOUTH_SMILE") >= 0 &&
                 rig_joint(r,"BN_SHOULDER_R") >= 0 && rig_joint(r,"BN_ELBOW_R") >= 0;
        if (!ok) {
            TraceLog(LOG_WARNING,"Missing or invalid Halloween model: %s",path);
            return false;
        }
    }
    RenderTexture2D *sheet = &cast->haunt_sheet;
    *sheet = LoadRenderTexture(SS*WIDE*COLS,SS*TALL*((H_GUESTS+COLS-1)/COLS));
    if (!IsRenderTextureValid(*sheet)) return false;
    GenTextureMipmaps(&sheet->texture);
    SetTextureFilter(sheet->texture,TEXTURE_FILTER_TRILINEAR);
    // The resolve shader averages four samples, so each may be a level sharper.
    rlTextureParameters(sheet->texture.id,RL_TEXTURE_MIPMAP_BIAS_RATIO,-100);
    return true;
}

void haunts_free(Cast *cast)
{
    for (int i = 0; i < H_GUESTS; ++i) {
        rig_free(&cast->haunts[i]);
        if (cast->haunt_skin[i].id) UnloadTexture(cast->haunt_skin[i]);
        free(cast->haunt_mask[i]);
    }
    if (cast->haunt_sheet.id) UnloadRenderTexture(cast->haunt_sheet);
    if (cast->casper_portrait.id) UnloadRenderTexture(cast->casper_portrait);
    if (cast->haunt_aura.id) UnloadShader(cast->haunt_aura);
    if (cast->haunt_outline.id) UnloadShader(cast->haunt_outline);
}

static void mix(const RigData *r, RigMatrix *to, const RigMatrix *from, float t)
{
    for (int i = 0; i < r->bones; ++i)
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 4; ++x) to[i].m[y][x] += t*(from[i].m[y][x]-to[i].m[y][x]);
}

static void add(const RigData *r, RigMatrix *pose, int clip, float frame, float weight)
{
    if (weight <= 0) return;
    RigMatrix other[48];
    rig_sample(r,clip,frame,other);
    mix(r,pose,other,weight);
}

static float looping(const RigData *r, int clip, SimClock clock)
{
    return (float)(clock.ticks%r->clips[clip].count+clock.remainder);
}

// One clip leads into the next over a few ticks instead of snapping.
static void strike(const RigData *r, const Haunt *h, SimClock clock, RigMatrix *pose)
{
    rig_sample(r,IDLE,looping(r,IDLE,clock),pose);
    const bool jenkins = h->kind == H_JENKINS_GUEST, slasher = h->kind == H_SLASHER_GUEST;
    if (h->meal && h->kind >= HAUNT_KINDS) {
        float f = fminf(49,(float)(h->ticks+clock.remainder));
        bool drink = h->meal == HAUNT_DRINKS;
        if (slasher) slasher_meal(r,pose,f,drink,h->left);
        else if (jenkins) {
            // Retiming belongs only to this meal. The driver uses clip 2 as supplied.
            float begin = drink ? 27 : 22, end = drink ? 51 : 33, last = drink ? 65 : 62;
            float time = drink ? 28 : 17;
            float src = f < 5 ? f*begin/5 : f < time ? begin+(end-begin)*(f-5)/(time-5) :
                        end+(last-end)*(f-time)/(49-time);
            rig_sample(r,drink ? 2 : EAT,src,pose);
        } else rig_sample(r,drink ? DRINK : EAT,f,pose);
        return;
    }
    add(r,pose,WALK,looping(r,WALK,clock),h->moving);
    if (h->anger > 0) {
        RigMatrix angry[48];
        int clip = slasher ? IDLE : jenkins ? 4 : ANGRY;
        rig_sample(r,clip,looping(r,clip,clock),angry);
        add(r,angry,ANGRY_WALK,looping(r,ANGRY_WALK,clock),h->moving);
        mix(r,pose,angry,h->anger);
    }
    if (!h->meal) return;
    enum { EASE = 5 };
    float end = haunt_meal_ticks(h->kind,h->meal)-1, f = fminf(end,(float)(h->ticks+clock.remainder));
    add(r,pose,h->meal == HAUNT_DRINKS ? DRINK : EAT,f,fminf(1,fminf(f,end-f)/EASE));
}

static Vector2 card(const RigData *r, const Vector3 *points, const char *name)
{
    int joint = rig_joint(r,name), n = 0;
    Vector2 sum = {0};
    for (int i = 0; i < r->vertices; ++i)
        if (r->points[i].joints[0] == joint) {
            sum.x += points[i].x;
            sum.y += points[i].y;
            ++n;
        }
    return n ? (Vector2){sum.x/n,sum.y/n} : sum;
}

static const char *serving(HauntKind kind, HauntMeal meal)
{
    return meal == HAUNT_DRINKS ? haunts[kind].glass : haunts[kind].plate;
}

static Vector2 lips(const RigData *r, const RigMatrix *pose, HauntKind kind)
{
    const RigMatrix *head = &pose[rig_joint(r,"BN_HEAD")];
    const float *lip = haunts[kind].lip, *x = head->m[0], *y = head->m[1];
    return (Vector2){unit*(x[0]*lip[0]+x[1]*lip[1]+x[2]*lip[2]+x[3]),
                     -unit*(y[0]*lip[0]+y[1]*lip[1]+y[2]*lip[2]+y[3])};
}

// A point on a posed drawing, in street pixels relative to the feet.
static Vector2 on_card(HauntKind kind, const RigMatrix *m, float x, float y)
{
    float scale = scale_of(kind);
    return (Vector2){scale*(m->m[0][3]-x*m->m[0][1]+y*m->m[0][2]),
                     -scale*(m->m[1][3]-x*m->m[1][1]+y*m->m[1][2]-floor_of(kind))};
}

static Vector2 guest_lips(const RigData *r, const RigMatrix *pose, const Haunt *h)
{
    bool drink = h->meal == HAUNT_DRINKS, angler = h->kind == H_ANGLER_GUEST, slasher = h->kind == H_SLASHER_GUEST;
    const char *name = drink ? "BN_MOUTH_SLURP" : angler ? "BN_MOUTH_OPEN" :
                       slasher ? "BN_MOUTH_FROWN" : "BN_MOUTH_YELL";
    return on_card(h->kind,&pose[rig_joint(r,name)],drink ? (slasher ? 1.56f : 1.3f) : angler ? .55f : .16f,
                   drink ? (angler ? .26f : -.08f) : .10f);
}

void pose_haunts(const Game *g, const Art *art)
{
    int n = haunt_count(g);
    Haunt figures[H_GUESTS];
    for (int i = 0; i < n; ++i) figures[i] = haunt_at(g,i);
    if (g->panel == HAUNT_PANEL && g->haunt_opened == g->day.season.opened) {
        // Fill only empty sheet cells. Even a completely blocked street
        // leaves all five ghosts recognizable on their order cards.
        bool posed[H_GUESTS] = {0};
        for (int i = 0; i < n; ++i) posed[figures[i].kind] = true;
        for (int i = 0; i < H_GUESTS; ++i)
            if (!posed[i] && halloween_guest(&g->day,i)) figures[n++] = (Haunt){.kind=i};
    }
    if (!n) return;
    Cast *cast = art->cast;
    begin_sheet(cast->haunt_sheet,cast->cutout);
    for (int i = 0; i < n; ++i) {
        const Haunt h = figures[i];
        const RigData *r = &cast->haunts[h.kind];
        RigMatrix pose[48];
        Vector3 points[2048];
        strike(r,&h,g->clock,pose);
        const Vector2 origin = {SS*(WIDE*(h.kind%COLS)+WIDE/2),SS*(TALL*(h.kind/COLS)+BASE)};
        const float scale = SS*scale_of(h.kind);
        Vector2 base = {origin.x,origin.y+scale*floor_of(h.kind)};
        draw_rig(r,pose,cast->haunt_skin[h.kind],base,(Vector2){scale,-scale},points);
        const Vector2 hand = card(r,points,serving(h.kind,h.meal));
        cast->haunt_hand[h.kind] = (Vector2){(hand.x-origin.x)/SS,(hand.y-origin.y)/SS};
        cast->haunt_mouth[h.kind] = h.kind < HAUNT_KINDS ? lips(r,pose,h.kind) : guest_lips(r,pose,&h);
        if (h.kind == H_ANGLER_GUEST)
            cast->angler_lamp = on_card(h.kind,&pose[rig_joint(r,"BN_ANTENNA")],3.64f,1.10f);
    }
    EndShaderMode();
    end_sheet();
    GenTextureMipmaps(&cast->haunt_sheet.texture);
}

Vector2 haunt_foot(const Game *g, const Haunt *h) { return cell_screen(g->camera,h->x,h->y); }

Rectangle haunt_box(const Game *g, const Haunt *h)
{
    Vector2 foot = haunt_foot(g,h);
    float z = zoom_scale(g->camera.zoom), w = z*haunts[h->kind].width, tall = z*haunts[h->kind].height;
    return (Rectangle){foot.x-.5f*w,foot.y-tall,w,tall};
}

Rectangle haunt_reach(const Game *g, const Haunt *h)
{
    Vector2 foot = haunt_foot(g,h);
    float z = zoom_scale(g->camera.zoom);
    return (Rectangle){foot.x-.5f*z*WIDE,foot.y-z*BASE,z*WIDE,z*TALL};
}

// Input can precede posing this frame. Sample the same rig and skin at the
// pointer, without a GPU readback or a one-frame lag on a turn. An opaque
// triangle at any depth is enough; later triangles belong to the same guest.
bool haunt_hit(const Game *g, const Art *art, const Haunt *h, Vector2 point)
{
    if (h->opacity <= 0 || !CheckCollisionPointRec(point,haunt_reach(g,h)) || !art->cast) return false;
    const RigData *r = &art->cast->haunts[h->kind];
    const unsigned char *mask = art->cast->haunt_mask[h->kind];
    Texture2D skin = art->cast->haunt_skin[h->kind];
    if (!mask || !r->points) return false;
    RigMatrix pose[48];
    Vector3 points[2048];
    strike(r,h,g->clock,pose);
    float z = scale_of(h->kind)*zoom_scale(g->camera.zoom);
    Vector2 origin = haunt_foot(g,h);
    origin.y += z*floor_of(h->kind);
    rig_project(r,pose,origin,(Vector2){h->left ? -z : z,-z},points);
    for (int i = 0; i < r->body_triangles; ++i) {
        const uint16_t *idx = &r->indices[3*i];
        Vector3 a = points[idx[0]], b = points[idx[1]], c = points[idx[2]];
        float det = (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
        if (fabsf(det) < .0001f) continue;
        float v = ((point.x-a.x)*(c.y-a.y)-(point.y-a.y)*(c.x-a.x))/det;
        float w = ((point.y-a.y)*(b.x-a.x)-(point.x-a.x)*(b.y-a.y))/det;
        if (v < 0 || w < 0 || v+w > 1) continue;
        const float *p = r->points[idx[0]].uv, *q = r->points[idx[1]].uv, *s = r->points[idx[2]].uv;
        float x = ((1-v-w)*p[0]+v*q[0]+w*s[0])*skin.width;
        float y = ((1-v-w)*p[1]+v*q[1]+w*s[1])*skin.height;
        int col = (int)fminf(skin.width-1,fmaxf(0,x)), row = (int)fminf(skin.height-1,fmaxf(0,y));
        size_t bit = (size_t)row*skin.width+col;
        if (mask[bit/8] & (1u << (bit%8))) return true;
    }
    return false;
}

static void draw_cell(const Art *art, const Haunt *h, Rectangle box, Color tint)
{
    Texture2D sheet = art->cast->haunt_sheet.texture;
    Rectangle src = {SS*WIDE*(h->kind%COLS),sheet.height-SS*TALL*(h->kind/COLS+1),
                     h->left ? -SS*WIDE : SS*WIDE,-SS*TALL};
    DrawTexturePro(sheet,src,box,(Vector2){0},0,tint);
}

void draw_haunt_card(const Art *art, const Haunt *h, Vector2 foot)
{
    BeginShaderMode(art->cast->resolve);
    draw_cell(art,h,(Rectangle){foot.x-WIDE/2,foot.y-BASE,WIDE,TALL},WHITE);
    EndShaderMode();
}

void draw_haunt(const Game *g, const Art *art, const Haunt *h, Color tint)
{
    const Cast *cast = art->cast;
    if (!cast->masking) BeginShaderMode(cast->resolve);
    draw_cell(art,h,haunt_reach(g,h),tint);
    if (!cast->masking) EndShaderMode();
}

void draw_haunt_aura(const Game *g, const Art *art, const Haunt *h, Color tint)
{
    BeginShaderMode(art->cast->haunt_aura);
    draw_cell(art,h,haunt_reach(g,h),tint);
    EndShaderMode();
}

void draw_haunt_outline(const Game *g, const Art *art, const Haunt *h, Color tint)
{
    BeginShaderMode(art->cast->haunt_outline);
    draw_cell(art,h,haunt_reach(g,h),tint);
    EndShaderMode();
}

static Vector2 on_street(const Game *g, const Haunt *h, Vector2 p)
{
    Vector2 foot = haunt_foot(g,h);
    float z = zoom_scale(g->camera.zoom);
    return (Vector2){foot.x+(h->left ? -z : z)*p.x,foot.y+z*p.y};
}

Vector2 haunt_hand(const Game *g, const Art *art, const Haunt *h)
{
    return on_street(g,h,art->cast->haunt_hand[h->kind]);
}

Vector2 angler_lamp(const Game *g, const Art *art, const Haunt *h)
{
    return on_street(g,h,art->cast->angler_lamp);
}

Vector2 haunt_mouth(const Game *g, const Art *art, const Haunt *h)
{
    return on_street(g,h,art->cast->haunt_mouth[h->kind]);
}

// A dish lies on the open palm until the mouth closes on it. A glass stays in
// the hand to the end. Both take a few ticks to come and go.
Rectangle haunt_dish_box(const Game *g, const Art *art, int index)
{
    enum { EASE = 4 };
    const Haunt h = haunt_at(g,index);
    const Texture2D dish = haunt_dish(g,art,index);
    const bool eats = h.meal == HAUNT_EATS;
    const bool guest = h.kind >= HAUNT_KINDS;
    const float end = eats ? haunt_bite_tick(h.kind) : guest ? 28 : haunt_meal_ticks(h.kind,h.meal);
    const float f = (float)(h.ticks+g->clock.remainder), left = fminf(1,(end-f)/EASE);
    if (!dish.id || !h.meal || left <= 0) return (Rectangle){0};
    float portion = .38f;
    if (guest) {
        portion = .41f-.15f*fminf(1,fmaxf(0,(f-5)/3));
        if (eats) portion *= h.kind == H_SLASHER_GUEST ? .72f : h.kind == H_ANGLER_GUEST ? .87f : 1;
    }
    const float size = portion*zoom_scale(g->camera.zoom)*haunts[h.kind].height*fminf(left,fminf(1,(f+1)/EASE));
    const float s = size/fmaxf(dish.width,dish.height), wide = s*dish.width, tall = s*dish.height;
    Vector2 p = haunt_hand(g,art,&h);
    if (guest) {
        float t = fminf(1,f/5), side = h.left ? -1 : 1;
        Vector2 lip = haunt_mouth(g,art,&h);
        float x = h.kind == H_ANGLER_GUEST ? .08f : h.kind == H_SLASHER_GUEST ? .36f : .34f;
        float y = h.kind == H_ANGLER_GUEST ? -.13f : h.kind == H_SLASHER_GUEST ? .21f : .16f;
        p.x += t*(lip.x+size*(eats ? side*x : -.21f)-p.x);
        p.y += t*(lip.y+size*(eats ? y : .44f)-p.y);
        return (Rectangle){p.x-.5f*wide,p.y-.5f*tall,wide,tall};
    }
    if (eats) {
        const Vector2 mouth = haunt_mouth(g,art,&h);
        p = (Vector2){mouth.x+left*(p.x-mouth.x),mouth.y+left*(p.y-mouth.y)};
    }
    return (Rectangle){p.x-.5f*wide,p.y-.7f*tall,wide,tall};
}

void draw_haunt_dish(const Game *g, const Art *art, int index, Color tint)
{
    const Texture2D dish = haunt_dish(g,art,index);
    const Rectangle box = haunt_dish_box(g,art,index);
    if (box.width > 0) DrawTexturePro(dish,(Rectangle){0,0,dish.width,dish.height},box,(Vector2){0},0,tint);
}

// Bubbles rise from the brew, swell and pop over the rim, at any hour.
void draw_brew(const Game *g, int facing, Rectangle box, float alpha)
{
    float s = box.width/95;
    for (int i = 0; i < 4; ++i) {
        const int period = 40+9*i;
        float age = (float)((g->clock.ticks+17*i)%period+g->clock.remainder)/period;
        float x = 34+13*((3*i+2)%4)+2*sinf(9*age+i), r = s*(2+4.5f*age);
        Vector2 p = {box.x+s*(facing & 1 ? 95-x : x),box.y+s*(21-26*age*age)};
        float a = alpha*fminf(1,fminf(8*age,9*(1-age)));
        DrawCircleV(p,r,Fade((Color){57,173,24,255},.85f*a));
        DrawRing(p,.78f*r,r,0,360,16,Fade((Color){25,92,12,255},a));
        DrawCircleV((Vector2){p.x-.32f*r,p.y-.36f*r},.26f*r,Fade((Color){226,255,196,255},a));
    }
}
