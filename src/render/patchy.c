#include "render/patchy.h"
#include "core/scenery.h"
#include "render/boardwalk.h"
#include "render/scenery.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---- pictures --------------------------------------------------------------- */

enum { CELL = 88, COLUMNS = 16 }; // Shadow cells as large as those of shadow_mask().

Rectangle patchy_shadow_cell(int picture)
{
    return (Rectangle){picture%COLUMNS*CELL,picture/COLUMNS*CELL,CELL,CELL};
}

static Image shadow_sheet(Image atlas)
{
    const int rows = (patchy_town.picture_count+COLUMNS-1)/COLUMNS;
    Image sheet = GenImageColor(COLUMNS*CELL,rows*CELL,BLANK);
    for (int i = 0; sheet.data && i < patchy_town.picture_count; ++i) {
        const PatchyPicture *p = &patchy_town.pictures[i];
        Image cut = ImageFromImage(atlas,(Rectangle){p->x,p->y,p->w,p->h});
        Image soft = soft_shadow(cut);
        UnloadImage(cut);
        if (!soft.data) {
            UnloadImage(sheet);
            return (Image){0};
        }
        const Rectangle at = patchy_shadow_cell(i);
        for (int y = 0; y < CELL; ++y)
            memcpy((Color *)sheet.data+((size_t)at.y+y)*sheet.width+(size_t)at.x,(Color *)soft.data+y*CELL,CELL*sizeof(Color));
        UnloadImage(soft);
    }
    return sheet;
}

bool patchy_load(Art *art)
{
    if (art->patchy.id) return true;
    const char *path = "desktop/patchy-town.png";
    Image atlas = art_read(path);
    if (!atlas.data) return false;
    Image sheet = shadow_sheet(atlas);
    const size_t count = (size_t)atlas.width*atlas.height;
    const Color *pixels = atlas.data;
    unsigned char *bits = calloc((count+7)/8,1);
    for (size_t i = 0; bits && i < count; ++i)
        if (pixels[i].a >= 48) bits[i/8] |= 1u << (i%8); // As in home_sprite_hit().
    art->patchy_bits = bits;
    // Both uploads consume their images, including on failure.
    bool pictures = art_upload(&art->patchy,atlas,path);
    bool shadows = art_upload(&art->patchy_shadows,sheet,"Patchy shadows");
    if (bits && pictures && shadows) return true;
    patchy_unload(art);
    return false;
}

void patchy_unload(Art *art)
{
    if (art->patchy.id) UnloadTexture(art->patchy);
    if (art->patchy_shadows.id) UnloadTexture(art->patchy_shadows);
    free(art->patchy_bits);
    art->patchy = art->patchy_shadows = (Texture2D){0};
    art->patchy_bits = NULL;
}

void draw_patchy_picture(const Art *art, const PatchyPicture *p, bool flipped, Rectangle box)
{
    if (!art->patchy.id) return;
    DrawTexturePro(art->patchy,(Rectangle){p->x,p->y,flipped ? -p->w : p->w,p->h},box,(Vector2){0},0,WHITE);
}

bool patchy_picture_hit(const Art *art, const PatchyPicture *p, bool flipped, Rectangle box, Vector2 point)
{
    if (!art->patchy_bits || !CheckCollisionPointRec(point,box)) return false;
    int x = (int)((point.x-box.x)*p->w/box.width), y = (int)((point.y-box.y)*p->h/box.height);
    if (x < 0 || y < 0 || x >= p->w || y >= p->h) return false;
    if (flipped) x = p->w-1-x;
    const size_t at = (size_t)(p->y+y)*art->patchy.width+p->x+x;
    return art->patchy_bits[at/8] >> (at%8) & 1;
}

/* ---- strollers -------------------------------------------------------------- */

enum { PAUSE = 3*SIM_HZ, CATCH_UP = 10*SIM_HZ };

typedef struct {
    Cell from, to;
    int elapsed, rest;
    unsigned steps;
} Stroll;

static struct {
    bool ready;
    unsigned long long ticks; // The clock at the last step.
    bool open[PATCHY_SIDE][PATCHY_SIDE]; // Streets with nothing on top.
    Stroll strolls[PATCHY_WALKERS];
    Game stage;
} visit;

static bool open_street(int x, int y)
{
    return x >= 0 && y >= 0 && x < patchy_town.width && y < patchy_town.height && visit.open[y][x];
}

static bool same_cell(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }

static bool reserved(int self, Cell c)
{
    for (int i = 0; i < patchy_town.walker_count; ++i)
        if (i != self && (same_cell(visit.strolls[i].to,c) || same_cell(visit.strolls[i].from,c))) return true;
    return false;
}

static void open_streets(void)
{
    const PatchyTown *t = &patchy_town;
    for (int y = 0; y < t->height; ++y)
        for (int x = 0; x < t->width; ++x) visit.open[y][x] = t->ground[y][x] == '#';
    for (int i = 0; i < t->thing_count; ++i) {
        const PatchyThing *o = &t->things[i];
        for (int y = 0; y < o->h; ++y)
            for (int x = 0; x < o->w; ++x) visit.open[o->y+y][o->x+x] = false;
    }
    for (int i = 0; i < t->walker_count; ++i)
        visit.strolls[i] = (Stroll){.from=t->walkers[i].start,.to=t->walkers[i].start,.rest=i*7%PAUSE};
}

// On along the street, now and then around a corner, and back only at its end.
static void next_cell(int i)
{
    static const Cell sides[] = {{1,0},{0,1},{-1,0},{0,-1}};
    Stroll *s = &visit.strolls[i];
    const Cell at = s->to, last = {at.x-s->from.x,at.y-s->from.y};
    const uint32_t h = cell_hash((int)++s->steps,i);
    int best = -1, score = -1;
    for (int k = 0; k < 4; ++k) {
        const Cell c = {at.x+sides[k].x,at.y+sides[k].y};
        if (!open_street(c.x,c.y) || reserved(i,c)) continue;
        int value = 100+(int)(h >> 8*k & 255);
        if (sides[k].x == last.x && sides[k].y == last.y) value += 140;
        if (sides[k].x == -last.x && sides[k].y == -last.y) value = 0;
        if (value > score) score = value, best = k;
    }
    s->from = at;
    s->elapsed = 0;
    if (best < 0 || h%23 == 0) s->rest = SIM_HZ+(int)(h >> 10)%PAUSE;
    else s->to = (Cell){at.x+sides[best].x,at.y+sides[best].y};
}

static void stroll_tick(void)
{
    Game *g = &visit.stage;
    for (int i = 0; i < patchy_town.walker_count; ++i) {
        const int who = patchy_town.walkers[i].who;
        Stroll *s = &visit.strolls[i];
        Walker *w = &g->walkers[who];
        const Vector2 before = w->position;
        if (s->rest) --s->rest;
        else if (same_cell(s->from,s->to) || ++s->elapsed >= stroll_step(who)) next_cell(i);
        const Vector2 step = {s->to.x-s->from.x,s->to.y-s->from.y};
        const float t = (float)s->elapsed/stroll_step(who);
        w->position = (Vector2){s->from.x+t*step.x,s->from.y+t*step.y};
        if (step.x || step.y) {
            w->left = step.x < step.y;
            w->uphill = step.x+step.y < 0;
        }
        animate_gait(g,who,(Vector2){w->position.x-before.x,w->position.y-before.y},true);
    }
}

bool patchy_walks(const Game *stage, int who)
{
    for (int i = 0; i < stage->elsewhere->walker_count; ++i)
        if (stage->elsewhere->walkers[i].who == who) return true;
    return false;
}

const Game *patchy_stage(const Game *g, TownCamera camera)
{
    Game *stage = &visit.stage;
    if (!visit.ready) {
        visit.ready = true;
        visit.ticks = g->clock.ticks;
        stage->mode = SANDBOX;
        stage->elsewhere = &patchy_town;
        stage->selected = stage->moving = stage->hovered = -1;
        stage->drag_food = -1;
        open_streets();
        for (int i = 0; i < patchy_town.walker_count; ++i) {
            const Cell c = patchy_town.walkers[i].start;
            stage->walkers[patchy_town.walkers[i].who].position = (Vector2){c.x,c.y};
        }
    }
    // Between two visits everybody simply waits.
    unsigned long long ticks = g->clock.ticks > visit.ticks ? g->clock.ticks-visit.ticks : 0;
    if (ticks > CATCH_UP) ticks = 1;
    while (ticks--) stroll_tick();
    visit.ticks = g->clock.ticks;
    stage->camera = camera;
    stage->sky_ticks = g->sky_ticks;
    stage->clock = g->clock;
    return stage;
}

/* ---- things ----------------------------------------------------------------- */

const Ride *patchy_ride(const PatchyThing *t)
{
    static Ride rides[RIDE_KINDS];
    Ride *ride = &rides[t->picture];
    *ride = (Ride){.id=thing_id(t->x,t->y),.kind=t->picture,.at={t->x,t->y},.facing=t->flipped};
    return ride;
}

const PatchyThing *patchy_pick(const Game *stage, const Art *art, Vector2 point)
{
    return patchy_pick_after(stage,art,point,NULL);
}

const PatchyThing *patchy_pick_after(const Game *stage, const Art *art, Vector2 point, const PatchyThing *after)
{
    const HomeView view = visible_homes(stage,art,(Rectangle){point.x-1,point.y-1,2,2});
    const PatchyThing *first = NULL, *found = NULL;
    for (size_t i = view.count; i-- > 0;) {
        const HomeSprite s = view.items[i];
        if (s.ride) {
            if (!ride_hit(stage,art,s.ride,point)) continue;
            for (int k = 0; k < stage->elsewhere->thing_count && !found; ++k) {
                const PatchyThing *t = &stage->elsewhere->things[k];
                if (t->kind == PATCHY_RIDE && thing_id(t->x,t->y) == s.ride->id) found = t;
            }
        } else if (s.thing && home_sprite_hit(stage,art,s,point)) found = s.thing;
        if (!found) continue;
        if (!after) break;
        if (!first) first = found;
        if (after == found) after = NULL;
        found = NULL;
    }
    free_home_view(view);
    return found ? found : first;
}

/* ---- for the visit ---------------------------------------------------------- */

void draw_patchy(const Game *stage, const Art *art)
{
    draw_landscape(stage,art);
    draw_boardwalk(stage,boardwalk_state(stage),art);
    draw_scenery(stage,art);
    draw_town(stage,art);
}

// The invitation and the first crossing precede the town atlas. All five
// pictures live with the regular HUD textures.
void draw_patchy_button(const Art *art, Vector2 c, float r)
{
    const Texture2D button = art->ui[UI_PATCHY_BUTTON];
    const Rectangle src = {0,0,button.width,button.height};
    Rectangle box = {c.x-r,c.y-r,2*r,2*r};
    DrawTexturePro(button,src,box,(Vector2){0,-4},0,Fade(BLACK,.32f));
    DrawTexturePro(button,src,box,(Vector2){0},0,WHITE);
}

void draw_patchy_speaker(const Art *art, int face, Rectangle box)
{
    // Restore the frame proportions in portraits.json after power-of-two packing.
    static const struct { UiImage image; float aspect; } faces[PATCHY_FACES] = {
        [PATCHY_EXCITED] = {UI_PATCHY_EXCITED,127.f/259},
        [POTTY_EXCITED] = {UI_POTTY_EXCITED,187.f/170},
        [POTTY_BORED] = {UI_POTTY_BORED,156.f/163}
    };
    if ((unsigned)face >= PATCHY_FACES) return;
    const Texture2D portrait = art->ui[faces[face].image];
    const float h = fminf(box.width/faces[face].aspect,box.height*(face == PATCHY_EXCITED ? 1 : .75f));
    const float w = h*faces[face].aspect;
    Rectangle dest = {box.x+(box.width-w)/2,box.y+box.height-h,w,h};
    DrawTexturePro(portrait,(Rectangle){0,0,portrait.width,portrait.height},dest,(Vector2){0},0,WHITE);
}

void draw_patchy_crossing(const Art *art)
{
    const Rectangle v = view_bounds();
    const Texture2D image = art->ui[UI_PATCHY_SPLASH];
    // Rows 14..590 at 16:9. Taller views reveal the violet border.
    const float h = image.width*v.height/VIEW_W, y = fminf(14,image.height-h);
    DrawTexturePro(image,(Rectangle){0,y,image.width,h},(Rectangle){0,v.y,VIEW_W,v.height},(Vector2){0},0,WHITE);
    if (v.x < 0) {
        DrawTexturePro(image,(Rectangle){0,y,2,h},(Rectangle){v.x,v.y,-v.x,v.height},(Vector2){0},0,WHITE);
        DrawTexturePro(image,(Rectangle){image.width-2,y,2,h},(Rectangle){VIEW_W,v.y,-v.x,v.height},(Vector2){0},0,WHITE);
    }
}
