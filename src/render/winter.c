/* The winter event in the street (HEX-305): Stan the elf foreman, the bottle shooter and
 * the snow. Both models are the supplied ones, each posed in a sheet of its own. */
#include "game.h"
#include "render/lighting.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>

/* ---- what happens ------------------------------------------------------- */

// Frames of each clip in stan.rig. 44 frames of his walk take him one tile, so
// .68 tiles a second is the supplied speed.
static const int stan_frames[STAN_CLIPS] = {50,60,50,50,50,38};
enum { STAN_STRIDE = 44, STAN_FADE = 5, STAN_VANISH = 24 };
#define STAN_PACE (.68f/SIM_HZ)

// The shooter's clip: three pumps, two harder ones, the shot and its recoil.
enum { PUMP = 30, LOAD_LOOP = 2*PUMP, WIND_UP = 3*PUMP, LAUNCH = WIND_UP+SHOT_TICKS, CLIP_END = 170 };
// The bottle then keeps its last speed until it's out of every view.
enum { FLIGHT_TICKS = 80, FLURRY_TICKS = 128 };

void stan_act(Winter *w, StanClip clip)
{
    if (clip == STAN_WALK || (unsigned)clip >= STAN_CLIPS || w->speed > 0) clip = STAN_IDLE;
    if (w->act == STAN_IDLE) {
        w->act = clip;
        w->act_ticks = 0;
        return;
    }
    // Let go of the last gesture first, or his arms would leap.
    w->next = clip;
    if (!w->cut) w->cut = STAN_FADE;
}

static void gesture(Winter *w)
{
    if (w->act == STAN_IDLE) return;
    if (w->speed > 0) stan_act(w,STAN_IDLE);
    if (++w->act_ticks < stan_frames[w->act] && (!w->cut || --w->cut)) return;
    w->act = w->next;
    w->next = STAN_IDLE;
    w->act_ticks = w->cut = 0;
}

void shooter_fire(Winter *w) { w->firing = true; }

void stan_send(Winter *w, Vector2 from, Vector2 post, bool left)
{
    if (!w->visitor || from.x != w->position.x || from.y != w->position.y) {
        w->position = w->last = from;
        w->faint = 1;
    }
    w->visitor = w->guided = true;
    w->leaving = false;
    w->post = post;
    w->post_left = left;
}

bool stan_ready(const Winter *w)
{
    return !w->guided || (w->position.x == w->post.x && w->position.y == w->post.y);
}

static void guide_stan(Winter *w)
{
    const float fade = 1.f/STAN_VANISH;
    if (w->leaving) {
        w->faint += fade;
        if (w->faint >= 1) w->visitor = w->guided = w->leaving = false;
        return;
    }
    w->faint = fmaxf(0,w->faint-fade);
    if (!w->guided || stan_ready(w)) return;
    Vector2 way = {w->post.x-w->position.x,w->post.y-w->position.y};
    float far = hypotf(way.x,way.y), part = far > STAN_PACE ? STAN_PACE/far : 1;
    w->position = part < 1 ? (Vector2){w->position.x+part*way.x,w->position.y+part*way.y} : w->post;
}

static void walk_stan(Winter *w)
{
    Vector2 v = {w->position.x-w->last.x,w->position.y-w->last.y};
    float distance = hypotf(v.x,v.y);
    // Arriving in town or being put elsewhere isn't a step.
    bool walking = w->visitor && distance > .0001f && distance < .25f;
    w->last = w->position;
    w->step = walking ? v : (Vector2){0};
    w->speed = walking ? distance*STAN_STRIDE : 0;
    w->stride = fmodf(w->stride+w->speed,(float)stan_frames[STAN_WALK]);
    w->weight = fminf(1,fmaxf(0,w->weight+(walking ? .22f : -.16f)));
    if (walking && v.x != v.y) w->left = v.x < v.y;
    else if (!walking && w->guided) w->left = w->post_left;
    w->idle_ticks = (w->idle_ticks+1)%stan_frames[STAN_IDLE];
    gesture(w);
}

static void work_shooter(Winter *w)
{
    if (w->flight && ++w->flight > FLIGHT_TICKS) w->flight = 0;
    // The pose is the same before and after every pump.
    if (!w->stroke || w->stroke == PUMP || w->stroke == LOAD_LOOP || w->stroke == CLIP_END) {
        if (w->firing) w->stroke = WIND_UP;
        else if (!w->loading || w->stroke != PUMP) w->stroke = 0;
        if (!w->firing && !w->loading) return;
    }
    if (++w->stroke != LAUNCH) return;
    w->flight = 1;
    w->firing = false;
}

void winter_step(Winter *w)
{
    w->flurry = fminf(1,fmaxf(0,w->flurry+(w->snow ? 1.f : -1.f)/FLURRY_TICKS));
    if (w->visitor) guide_stan(w);
    walk_stan(w);
    if (w->due > 0 && !w->firing && stan_ready(w)) {
        --w->due;
        shooter_fire(w);
    }
    work_shooter(w);
    if (shooter_launched(w)) stan_act(w,STAN_CHEER);
}

/* ---- models ------------------------------------------------------------- */

// Pixels at 100% zoom. The cell leaves room for his cheer, the box is the man.
enum { FINE = 3, STAN_CELL = 88, STAN_BASE = 85, STAN_WIDTH = 48, STAN_HEIGHT = 73 };
#define STAN_SCALE 11.6f
#define STAN_FLOOR .23f

// The shooter's sheet takes the place of its still picture, at the same four pixels
// to one. Keep in step with tools/bottle_shooter.py.
enum { SHOOTER_WIDTH = 256, SHOOTER_HEIGHT = 284 };
static const Vector2 shooter_origin = {162,222};
#define SHOOTER_SCALE 72.4f
// The bottle in the sheet of parts, and around its joint in the model.
static const Rectangle bottle_part = {167,26,44.5f,91}, bottle_box = {-.212f,-1.254f,.322f,.656f};

bool winter_init(Cast *cast)
{
    static const char *const names[] = {"stan","bottle-shooter"};
    RigData *rigs[] = {&cast->stan,&cast->shooter};
    for (int i = 0; i < 2; ++i) {
        char path[1024];
        snprintf(path,sizeof path,"%sassets/desktop/rigs/%s.rig",GetApplicationDirectory(),names[i]);
        bool ok = rig_load(rigs[i],path);
        for (int j = 0; ok && !i && j < STAN_CLIPS; ++j) ok = rigs[i]->clips[j].count == stan_frames[j];
        if (ok && i) ok = rigs[i]->clips[0].count == CLIP_END && rig_joint(rigs[i],"BN_BOTTLE") >= 0;
        if (!ok) {
            TraceLog(LOG_WARNING,"Missing or invalid winter model: %s",path);
            return false;
        }
    }
    cast->stan_sheet = LoadRenderTexture(STAN_CELL*FINE,STAN_CELL*FINE);
    cast->shooter_sheet = LoadRenderTexture(SHOOTER_WIDTH,SHOOTER_HEIGHT);
    if (!IsRenderTextureValid(cast->stan_sheet) || !IsRenderTextureValid(cast->shooter_sheet)) return false;
    SetTextureFilter(cast->stan_sheet.texture,TEXTURE_FILTER_BILINEAR);
    GenTextureMipmaps(&cast->shooter_sheet.texture);
    SetTextureFilter(cast->shooter_sheet.texture,TEXTURE_FILTER_TRILINEAR);
    cast->shooter_frame = -1;
    return true;
}

void winter_free(Cast *cast)
{
    rig_free(&cast->stan);
    rig_free(&cast->shooter);
    if (cast->stan_skin.id) UnloadTexture(cast->stan_skin);
    if (cast->shooter_skin.id) UnloadTexture(cast->shooter_skin);
    if (cast->stan_sheet.id) UnloadRenderTexture(cast->stan_sheet);
    if (cast->shooter_sheet.id) UnloadRenderTexture(cast->shooter_sheet);
}

static void add_clip(const RigData *r, RigMatrix *pose, int clip, float frame, float amount)
{
    RigMatrix other[48];
    if (amount <= 0) return;
    rig_sample(r,clip,frame,other);
    for (int i = 0; i < r->bones; ++i)
        for (int j = 0; j < 12; ++j)
            pose[i].m[j/4][j%4] += amount*(other[i].m[j/4][j%4]-pose[i].m[j/4][j%4]);
}

static void stan_pose(const RigData *r, const Winter *w, float now, RigMatrix *pose)
{
    rig_sample(r,STAN_IDLE,w->idle_ticks+now,pose);
    if (w->act != STAN_IDLE) {
        // All clips start and end in the same stance, but he may be asked in mid-breath.
        float t = w->act_ticks+now, left = stan_frames[w->act]-t;
        float amount = fminf(1,fminf(t,left)/STAN_FADE);
        if (w->cut) amount *= (w->cut-now)/STAN_FADE;
        add_clip(r,pose,w->act,t,amount);
    }
    add_clip(r,pose,STAN_WALK,w->stride+w->speed*(now-1),w->weight);
}

static void pose_stan(const Game *g, Cast *cast)
{
    RigMatrix pose[48];
    stan_pose(&cast->stan,&g->winter,(float)g->clock.remainder,pose);
    Vector2 origin = {.5f*STAN_CELL*FINE,(STAN_BASE+STAN_SCALE*STAN_FLOOR)*FINE};
    pose_sheet(&cast->stan,pose,cast->stan_skin,cast->cutout,cast->stan_sheet,origin,
               (Vector2){STAN_SCALE*FINE,-STAN_SCALE*FINE});
}

void pose_winter(const Game *g, const Art *art)
{
    Cast *cast = art->cast;
    const Winter *w = &g->winter;
    if (g->mode == STORY && w->visitor) pose_stan(g,cast);
    float frame = w->stroke ? fminf(CLIP_END-1,w->stroke-1+(float)g->clock.remainder) : 0;
    if (frame == cast->shooter_frame) return;
    cast->shooter_frame = frame;
    RigMatrix pose[48];
    rig_sample(&cast->shooter,0,frame,pose);
    // Rendered upside down, the finished picture reads like any loaded one.
    pose_sheet(&cast->shooter,pose,cast->shooter_skin,cast->cutout,cast->shooter_sheet,
               (Vector2){shooter_origin.x,SHOOTER_HEIGHT-shooter_origin.y},(Vector2){SHOOTER_SCALE,SHOOTER_SCALE});
    GenTextureMipmaps(&cast->shooter_sheet.texture);
}

/* ---- in the street ------------------------------------------------------ */

Rectangle stan_box(const Game *g)
{
    const Winter *w = &g->winter;
    float z = zoom_scale(g->camera.zoom), lag = 1-(float)g->clock.remainder;
    Vector2 feet = cell_screen(g->camera,w->position.x-w->step.x*lag,w->position.y-w->step.y*lag);
    return (Rectangle){feet.x-.5f*STAN_WIDTH*z,feet.y-STAN_HEIGHT*z,STAN_WIDTH*z,STAN_HEIGHT*z};
}

void draw_stan_layer(const Art *art, Rectangle box, bool left, Color tint)
{
    Texture2D sheet = art->cast->stan_sheet.texture;
    float z = box.height/STAN_HEIGHT;
    Rectangle src = {0,0,left ? -sheet.width : sheet.width,-sheet.height};
    Rectangle dst = {box.x+.5f*(box.width-STAN_CELL*z),box.y+box.height-STAN_BASE*z,STAN_CELL*z,STAN_CELL*z};
    DrawTexturePro(sheet,src,dst,(Vector2){0},0,tint);
}

void draw_stan(const Art *art, Rectangle box, bool left, Color tint)
{
    BeginShaderMode(art->cast->resolve);
    draw_stan_layer(art,box,left,tint);
    EndShaderMode();
}

// The middle of its joint in pixels at 100%, from the foot of a shooter facing right.
typedef struct { float x, y, size, turn; } Bottle;

static Bottle bottle_at(const RigData *r, float ticks)
{
    const int joint = rig_joint(r,"BN_BOTTLE");
    const float frame = LAUNCH-1+ticks, past = fmaxf(0,frame-(CLIP_END-1));
    const RigMatrix *last = r->clips[0].frames+(CLIP_END-1)*r->bones+joint, *before = last-r->bones;
    RigMatrix pose[48];
    rig_sample(r,0,frame-past,pose);
    const RigMatrix *m = &pose[joint];
    const float unit = SHOOTER_SCALE*catalog[BOTTLE_SHOOTER].width/SHOOTER_WIDTH;
    return (Bottle){unit*(m->m[0][3]+past*(last->m[0][3]-before->m[0][3])),
                    -unit*(m->m[1][3]+past*(last->m[1][3]-before->m[1][3])),
                    unit*hypotf(m->m[0][0],m->m[1][0]),-RAD2DEG*atan2f(m->m[1][0],m->m[0][0])};
}

void draw_bottle(const Game *g, const Art *art, Rectangle shooter, int facing)
{
    const int flight = g->winter.flight;
    if (!flight) return;
    const Bottle b = bottle_at(&art->cast->shooter,flight-1+(float)g->clock.remainder);
    const float side = (facing & 1) ? -1 : 1, z = shooter.width/catalog[BOTTLE_SHOOTER].width;
    const Vector2 at = {shooter.x+shooter.width*foot_across(BOTTLE_SHOOTER,facing)+side*z*b.x,
                        shooter.y+shooter.height*shooter_origin.y/SHOOTER_HEIGHT+z*b.y};
    Rectangle src = bottle_part, box = bottle_box;
    if (side > 0) src.width = -src.width; // The sheet has it the other way round.
    else box.x = -box.x-box.width;
    const float size = z*b.size, alpha = fminf(1,.1f*(FLIGHT_TICKS-flight)); // Only a very tall window sees it fade.
    DrawTexturePro(art->cast->shooter_skin,src,(Rectangle){at.x,at.y,size*box.width,size*box.height},
                   (Vector2){-size*box.x,-size*box.y},side*b.turn,Fade(WHITE,alpha));
}

/* ---- snow --------------------------------------------------------------- */

static uint32_t scatter(int x, int y, int i)
{
    uint32_t h = (uint32_t)x*0x9e3779b1u ^ (uint32_t)y*0x85ebca77u ^ (uint32_t)i*0xc2b2ae3du;
    h = (h ^ h>>15)*0x2c1b3c6du;
    h = (h ^ h>>12)*0x297a2d39u;
    return h ^ h>>15;
}

// Every square of the town has its few flakes, so they keep their place when the
// camera moves. Each falls through its square and starts again at the top, faded
// at both ends. Nothing is stored and nothing settles.
void draw_snow(const Game *g, const Art *art)
{
    enum { SQUARE = 256, FLAKES = 9 };
    const float thick = g->winter.flurry;
    if (g->mode != STORY || thick <= 0) return;
    const float z = zoom_scale(g->camera.zoom), side = SQUARE*z;
    const Rectangle view = view_bounds();
    const Vector2 origin = cell_screen(g->camera,0,0);
    const double seconds = ((double)g->clock.ticks+g->clock.remainder)/SIM_HZ;
    const Color tint = bubble_tint(g->sky_ticks);
    int left = (int)floorf((view.x-origin.x)/side)-1, right = (int)floorf((view.x+view.width-origin.x)/side)+1;
    int top = (int)floorf((view.y-origin.y)/side), bottom = (int)floorf((view.y+view.height-origin.y)/side);
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x)
            for (int i = 0; i < FLAKES; ++i) {
                uint32_t h = scatter(x,y,i);
                float a = (h & 1023)/1024.f, b = (h>>10 & 1023)/1024.f, c = (h>>20 & 1023)/1024.f;
                // The large ones are nearer, so they fall faster.
                double turn = seconds*(24+26*c)/SQUARE+a;
                float fall = (float)(turn-floor(turn));
                float sway = 9*(float)sin(seconds*(.7+.5*b)+6.283*a);
                float size = fmaxf(3.5f,(4.5f+5.5f*c*c)*z);
                float alpha = .9f*thick*fminf(1,9*fminf(fall,1-fall));
                Rectangle flake = {origin.x+side*(x+b)+sway*z-.5f*size,origin.y+side*(y+fall)-.5f*size,size,size};
                DrawTexturePro(art->flake,(Rectangle){0,0,art->flake.width,art->flake.height},flake,
                               (Vector2){0},0,Fade(tint,alpha));
            }
}
