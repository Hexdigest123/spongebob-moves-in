/* A stand-in for the drawing of Patchy's town: flat ground, the catalog's sprites
 * and a bare lot for everything the catalog doesn't have. */
#include "render/patchy.h"
#include "core/patchy_map.h"
#include "render/lighting.h"

bool patchy_load(Art *art)
{
    (void)art;
    return true;
}

const Game *patchy_stage(const Game *g, TownCamera camera)
{
    static Game stage;
    static Cell routes[PATCHY_WALKERS][PATCHY_ROUTE];
    static bool ready;
    if (!ready) {
        ready = true;
        stage.selected = stage.moving = stage.hovered = stage.drag_food = -1;
        for (int i = 0; i < patchy_town.walker_count; ++i) patchy_route(&patchy_town,i,routes[i]);
    }
    stage.camera = camera;
    stage.sky_ticks = g->sky_ticks;
    stage.clock = g->clock;
    for (int i = 0; i < patchy_town.walker_count; ++i) {
        // Everybody starts somewhere else on the way.
        const unsigned long long now = g->clock.ticks+577u*(unsigned)i+1;
        const PatchySpot last = patchy_on_route(routes[i],SIM_HZ,now-1), at = patchy_on_route(routes[i],SIM_HZ,now);
        const int who = patchy_town.walkers[i].who;
        const Vector2 step = {at.x-last.x,at.y-last.y};
        stage.walkers[who].position = (Vector2){at.x,at.y};
        stage.walkers[who].left = at.left;
        stage.walkers[who].uphill = at.uphill;
        stage.gait[who] = (Gait){.step=step,.distance=(float)(now%2400),.weight=step.x || step.y};
    }
    return &stage;
}

// Many lots are larger than in the catalog. Its picture stands in the middle.
static Rectangle picture_box(const Game *stage, const Art *art, const PatchyThing *t)
{
    const Footprint own = oriented(footprints[t->kind],t->flipped);
    const Vector2 from = cell_screen(stage->camera,t->x+(own.w-1)*.5,t->y+(own.h-1)*.5);
    const Vector2 to = cell_screen(stage->camera,t->x+(t->w-1)*.5,t->y+(t->h-1)*.5);
    Rectangle box = object_box(stage,art,(Object){t->kind,t->x,t->y},t->flipped);
    box.x += to.x-from.x;
    box.y += to.y-from.y;
    return box;
}

static void lot(TownCamera camera, int x, int y, int w, int h, Color color)
{
    const Vector2 north = cell_screen(camera,x-.5,y-.5), east = cell_screen(camera,x+w-.5,y-.5);
    const Vector2 south = cell_screen(camera,x+w-.5,y+h-.5), west = cell_screen(camera,x-.5,y+h-.5);
    DrawTriangle(north,west,south,color);
    DrawTriangle(north,south,east,color);
}

static void draw_thing(const Game *stage, const Art *art, const PatchyThing *t)
{
    if (t->kind < 0) {
        lot(stage->camera,t->x,t->y,t->w,t->h,(Color){150,140,170,255});
        return;
    }
    const bool turned = t->flipped && art->reverse[t->kind].id;
    const Texture2D tex = turned ? art->reverse[t->kind] : art->objects[t->kind];
    DrawTexturePro(tex,(Rectangle){0,0,t->flipped && !turned ? -tex.width : tex.width,tex.height},
                   picture_box(stage,art,t),(Vector2){0},0,WHITE);
}

void draw_patchy(const Game *stage, const Art *art)
{
    const PatchyTown *town = &patchy_town;
    const Rectangle view = view_bounds();
    DrawRectangleRec(view,(Color){43,110,133,255});
    for (int y = 0; y < town->height; ++y)
        for (int x = 0; x < town->width; ++x) {
            const char c = town->ground[y][x];
            if (c == ' ' || c == '~') continue;
            lot(stage->camera,x,y,1,1,c == '#' ? (Color){122,128,140,255} :
                c == '=' ? (Color){171,124,80,255} : (Color){235,219,193,255});
        }
    bool drawn[PATCHY_WALKERS] = {false};
    for (int i = 0; i <= town->thing_count; ++i) {
        const PatchyThing *t = i < town->thing_count ? &town->things[i] : NULL;
        for (int k = 0; k < town->walker_count; ++k) {
            const int who = town->walkers[k].who;
            const Vector2 at = stage->walkers[who].position;
            if (drawn[k] || (t && 2*(at.x+at.y) >= 2*(t->x+t->y)+t->w+t->h-2)) continue;
            drawn[k] = true;
            draw_actor(art,who,resident_box(stage,who),stage->walkers[who].left,WHITE);
        }
        if (t) draw_thing(stage,art,t);
    }
    DrawRectangleRec(view,Fade((Color){12,22,70,255},.5f*night_amount(stage->sky_ticks)));
}

const PatchyThing *patchy_pick(const Game *stage, const Art *art, Vector2 point)
{
    const int below = patchy_thing_at(&patchy_town,screen_cell(stage->camera,point));
    for (int i = patchy_town.thing_count-1; i >= 0; --i) {
        const PatchyThing *t = &patchy_town.things[i];
        if (i == below || (t->kind >= 0 && CheckCollisionPointRec(point,picture_box(stage,art,t)))) return t;
    }
    return NULL;
}

void draw_patchy_button(const Art *art, Vector2 c, float r)
{
    (void)art;
    DrawLineEx((Vector2){c.x-r*.4f,c.y+r*.8f},(Vector2){c.x-r*.4f,c.y-r*.8f},r*.18f,(Color){82,44,20,255});
    DrawTriangle((Vector2){c.x-r*.3f,c.y-r*.8f},(Vector2){c.x-r*.3f,c.y+r*.1f},(Vector2){c.x+r*.8f,c.y-r*.35f},
                 (Color){250,190,60,255});
}

void draw_patchy_speaker(const Art *art, int face, Rectangle box)
{
    (void)art; (void)face;
    const float x = box.x+box.width*.5f, foot = box.y+box.height, r = box.height*.2f;
    const Color plain = {104,158,178,255};
    DrawRectangleRounded((Rectangle){x-2*r,foot-2*r,4*r,2*r},.8f,12,plain);
    DrawCircleV((Vector2){x,foot-3.2f*r},r,plain);
}

void draw_patchy_crossing(const Art *art, bool home, float done)
{
    (void)art; (void)home; (void)done;
    const Rectangle v = view_bounds();
    DrawRectangleGradientV((int)v.x-1,(int)v.y-1,(int)v.width+2,(int)v.height+2,
                           (Color){43,110,133,255},(Color){12,54,84,255});
}
