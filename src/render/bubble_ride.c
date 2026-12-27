#include "game.h"
#include "render/lighting.h"
#include "render/outfit_art.h"

#include <math.h>
#include <stdlib.h>

static bool willing(const Game *g, int who)
{
    const FirstDay *d = &g->day;
    const Walker *w = &g->walkers[who];
    bool aboard = g->encounters.rider == who+1;
    if (!resident_available(g,who) || w->phase != STROLL || w->offsite || w->at_work ||
        w->lifting || w->lagoon_guest || w->approach || w->teleport || w->build_site ||
        g->lagoon_walker == who+1 || (!aboard && d->visits[who]) || day_trip(d,who) >= 0 ||
        day_working(d,who) || day_job(d,who).phase != WORK_IDLE || (!aboard && reacting(g,who)) ||
        (!aboard && (g->focus_left > 0 || g->activity_open) && g->focus_who == who)) return false;

    // Unclaimed shared jobs can outlive their timers and the trip home.
    if (d->school.members & resident_bit(who)) return false;
    if (d->beach.kind && (who == LARRY || (who == SANDY && d->beach.kind == CONTEST))) return false;
    if (who == SPONGEBOB && (d->leash.kind || d->work[SANDY].phase == WORK_SPAR_READY)) return false;
    if (who == PLANKTON && d->lab_ticks) return false;
    if (who == SQUIDWARD && ((!aboard && g->clarinet_left) || g->encounters.retreat)) return false;
    if (who == KRABS && g->coin.left) return false;
    if ((who == KRABS || who == PLANKTON) && g->encounters.rivals.phase) return false;
    return !g->police_grin || (who != PATRICK && who != OFFICER_TALL && who != OFFICER_SHORT);
}

static bool open_cell(const Game *g, Cell c)
{
    bool open = street_layout(g) ?
        city_owned(g->city,c) && !city_at(g->city,c) && !city_obstacle(g->city,c) :
        day_owned(&g->day,c) && town_at(&g->town,footprints,c) < 0;
    return open && day_clearing(&g->day,c,0) < 0 && day_clearing(&g->day,c,1) < 0;
}

static bool same(Cell a, Cell b)
{
    return a.x == b.x && a.y == b.y;
}

// The walker never leaves the street planner. Validate the actual stride,
// not the rounded foot (which changes cells halfway through a step).
static bool landing(const Game *g, int who)
{
    const Walker *w = &g->walkers[who];
    Cell a = w->cell, b = a;
    if (!open_cell(g,a)) return false;
    if (w->elapsed) {
        if (w->elapsed < 0 || w->elapsed >= w->duration || w->remaining <= 0 ||
            w->remaining > TOWN_SIZE*TOWN_SIZE) return false;
        b = w->route[w->remaining-1];
        if (!open_cell(g,b) || llabs((int64_t)a.x-b.x)+llabs((int64_t)a.y-b.y) != 1) return false;
    }
    float u = w->elapsed ? (float)w->elapsed/w->duration : 0;
    if (fabsf(w->position.x-(a.x+u*(b.x-a.x))) > .001f ||
        fabsf(w->position.y-(a.y+u*(b.y-a.y))) > .001f) return false;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (i == who || !resident_available(g,i)) continue;
        const Walker *other = &g->walkers[i];
        if (same(other->cell,a) || same(other->cell,b)) return false;
        if (other->elapsed && other->remaining > 0 && other->remaining <= TOWN_SIZE*TOWN_SIZE) {
            Cell next = other->route[other->remaining-1];
            if (same(next,a) || same(next,b)) return false;
        }
    }
    return true;
}

static Vector2 separation(const Game *g, int who)
{
    Vector2 a = g->walkers[SPONGEBOB].position, b = g->walkers[who].position;
    return project(b.x-a.x,b.y-a.y);
}

static bool within_reach(Vector2 delta)
{
    return fabsf(delta.x) >= 60 && fabsf(delta.x) <= 208 && fabsf(delta.y) <= 72;
}

void bubble_invite(Game *g)
{
    g->encounters.rider = 0;
    if (g->mode != STORY || !willing(g,SPONGEBOB)) return;
    int rider = -1;
    float best = INFINITY;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (i == SPONGEBOB || !willing(g,i)) continue;
        Vector2 delta = separation(g,i);
        if (!within_reach(delta) || !landing(g,i)) continue;

        float score = fabsf(fabsf(delta.x)-120)+1.4f*fabsf(delta.y);
        // A rider on the far side of a house can rise above its roof.
        // Prefer an open view, but don't lose the event to a tall facade.
        Vector2 p = g->walkers[i].position;
        if (walk_obscured(&g->town,project(p.x,p.y))) score += 240;
        if (score < best) {
            best = score;
            rider = i;
        }
    }
    if (rider < 0) return;
    // Fit the animation to the headroom at launch. A crowded HUD can
    // shorten the rise, but it can't change who rides or pause a new walker.
    float z = zoom_scale(g->camera.zoom);
    Rectangle b = resident_box(g,rider);
    float room = b.y-view_bounds().y-80-(day_hungry(&g->day,rider) ? 65 : 28*z);
    g->encounters.lift_scale = fminf(1,fmaxf(35*z,room)/(92*z));
    g->encounters.rider = rider+1;
}

bool bubble_rider(const Game *g, int who)
{
    const Encounters *e = &g->encounters;
    return g->mode == STORY && e->kind == GIANT_BUBBLE && e->left > 0 &&
           (unsigned)who < RESIDENT_COUNT && who != SPONGEBOB && e->rider == who+1 &&
           willing(g,SPONGEBOB) && willing(g,who) && within_reach(separation(g,who)) && landing(g,who);
}

bool bubble_left(const Game *g)
{
    int who = g->encounters.rider-1;
    return bubble_rider(g,who) ? separation(g,who).x < 0 : g->walkers[SPONGEBOB].left;
}

static float age_seconds(const Game *g)
{
    return BUBBLE_TICKS/SIM_HZ-(g->encounters.left-(float)g->clock.remainder)/SIM_HZ;
}

static float ease(float t)
{
    float u = fmaxf(0,fminf(1,t));
    return u*u*(3-2*u);
}

static Vector2 drift(const Game *g, float age, float side, float z)
{
    float t = fminf(age,BUBBLE_BURST)-1.12f;
    float rise = ease(t/1.53f);
    float x = ease(t/1.05f)*(17+12*sinf(2.8f*t-1));
    float h = rise*(82+8*sinf(4*t+1))*g->encounters.lift_scale;
    if (age > BUBBLE_BURST) {
        float fall = (age-BUBBLE_BURST)/.40f;
        float bounce = (age-BUBBLE_BURST-.40f)/.20f;
        x *= 1-ease(fall);
        h = fall < 1 ? h*(1-fall*fall) : bounce < 1 ? 28*bounce*(1-bounce) : 0;
    }
    return (Vector2){side*x*z,-h*z};
}

Rectangle bubble_lift(const Game *g, int who, Rectangle ground)
{
    Vector2 offset = drift(g,age_seconds(g),separation(g,who).x < 0 ? -1 : 1,zoom_scale(g->camera.zoom));
    ground.x += offset.x;
    ground.y += offset.y;
    return ground;
}

static void burst(Texture2D tex, Vector2 p, float r, float age, Color tint)
{
    Rectangle src = {0,0,tex.width,tex.height};
    float u = (age-BUBBLE_BURST)/.65f;
    for (int i = 0; i < 12; ++i) {
        float a = PI*i/6, d = r*(1+u*.8f), s = r*(.24f+.1f*(i%3))*(1-u);
        Rectangle dest = {p.x+d*cosf(a)-s/2,p.y+d*sinf(a)-s/2,s,s};
        DrawTexturePro(tex,src,dest,(Vector2){0},0,tint);
    }
}

static void solo(Texture2D tex, Rectangle b, float age, bool left, Color tint)
{
    float size = b.width, side = left ? -1 : 1;
    float u = fminf(1,age/2.6f);
    float r = size*(.09f+1.25f*u*u*(3-2*u));
    Vector2 p = {b.x+size/2+side*(size*.39f+r),b.y+b.height*.43f-r*.55f};
    p.y -= size*fmaxf(0,age-2.6f);
    Rectangle src = {0,0,tex.width,tex.height};
    if (age < BUBBLE_BURST) {
        DrawCircleV(p,r,ColorTint((Color){53,199,255,89},tint));
        DrawTexturePro(tex,src,(Rectangle){p.x-r,p.y-r,2*r,2*r},(Vector2){0},0,
                       ColorTint((Color){190,249,255,225},tint));
        DrawRing(p,.91f*r,r,202,256,24,tint);
        DrawRing(p,.94f*r,r,23,106,24,ColorTint((Color){255,165,227,234},tint));
        DrawCircleV((Vector2){p.x-.38f*r,p.y-.59f*r},.11f*r,tint);
    } else burst(tex,p,r,age,tint);
}

void draw_giant_bubble(const Game *g, const Art *art)
{
    Texture2D tex = art->ui[UI_BUBBLE];
    Color tint = bubble_tint(g->sky_ticks);
    float age = age_seconds(g);
    Rectangle host = resident_box(g,SPONGEBOB);
    int who = g->encounters.rider-1;
    if (!bubble_rider(g,who)) {
        solo(tex,host,age,g->walkers[SPONGEBOB].left,tint);
        return;
    }

    Rectangle b = resident_shape(g,who,resident_box(g,who));
    float z = zoom_scale(g->camera.zoom), side = separation(g,who).x < 0 ? -1 : 1;
    float radius = fmaxf(63*z,.5f*hypotf(b.width,b.height)+10*z);
    Vector2 p = {b.x+b.width*.5f,b.y+b.height*.47f};
    if (age >= BUBBLE_BURST) {
        // The spray stays at the crest while the passenger falls out.
        Vector2 now = drift(g,age,side,z), crest = drift(g,BUBBLE_BURST,side,z);
        p.x += crest.x-now.x;
        p.y += crest.y-now.y;
        burst(tex,p,radius,age,tint);
        return;
    }

    float scoop = ease((age-.18f)/1.01f);
    float grow = ease(age/1.26f);
    float r = 5*z+(radius-5*z)*grow;
    float flutter = sinf(10*(age-1.18f))*expf(-2*fabsf(age-1.18f));
    r *= 1+.08f*flutter;
    float mouth = host.x+host.width*.5f+side*(host.width*.39f+r);
    p.x += (mouth-p.x)*(1-scoop);
    p.y += (host.y+host.height*.43f-r*.38f-p.y)*(1-scoop)+13*z*sinf(PI*scoop);

    // A clear center keeps the actor's colors. Roll the two reflections
    // around the film as it catches the passenger and rights itself.
    float roll = 7*sinf(3*age)+12*flutter;
    DrawTexturePro(tex,(Rectangle){0,0,tex.width,tex.height},
                   (Rectangle){p.x-r,p.y-r,2*r,2*r},(Vector2){0},0,
                   ColorTint((Color){110,226,255,133},tint));
    DrawRing(p,.97f*r,r,0,360,72,ColorTint((Color){196,251,255,232},tint));
    DrawRing(p,.92f*r,.98f*r,201+roll,244+roll,20,tint);
    DrawRing(p,.93f*r,.98f*r,24+roll,113+roll,28,ColorTint((Color){255,169,231,220},tint));
    float a = (254+roll)*DEG2RAD;
    DrawCircleV((Vector2){p.x+.88f*r*cosf(a),p.y+.88f*r*sinf(a)},.054f*r,tint);
}
