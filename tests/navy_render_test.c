/* Navy reunion art on the town map. No saved lots or dialogue required. */
#include "editor.h"
#include "render/lighting.h"
#include "render/shadows.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
enum { DAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

static const struct {
    int kind, side, width, height, sill_x, sill_y;
} frames[] = {
    {CONVENTION_HALL,3,335,576,248,549},
    {KRABS_LOCKER,1,101,162,75,148},
    {EMPTY_DUMPSTER,1,182,198,0,0}
};

static void entrances(void)
{
    for (size_t i = 0; i < sizeof frames/sizeof *frames; ++i) {
        int kind = frames[i].kind, side = frames[i].side;
        CHECK(footprints[kind].w == side && footprints[kind].h == side);
        CHECK(catalog_flippable(kind) && catalog_rotatable(kind) == (kind != EMPTY_DUMPSTER));
        if (kind == EMPTY_DUMPSTER) continue;
        float scale = catalog[kind].width/frames[i].width;
        float x = scale*(frames[i].sill_x-frames[i].width*.5f);
        float y = scale*(frames[i].sill_y-frames[i].height*catalog[kind].anchor);
        float mid = (side-1)*.5f;
        for (int facing = 0; facing < 4; ++facing) {
            Vector2 d = building_door((Object){kind,0,0},facing);
            Vector2 p = project(d.x-mid,d.y-mid);
            CHECK(fabsf(p.x-((facing == 1 || facing == 2) ? -x : x)) < .01f);
            CHECK(fabsf(p.y-(facing >= 2 ? -y : y)) < .01f);
            float edge = facing & 1 ? d.y : d.x;
            CHECK(fabsf(edge-(facing >= 2 ? -.5f : side-.5f)) < .2f);
        }
    }
}

static Image capture(void)
{
    BeginDrawing();
    ClearBackground(BEIGE);
    BeginMode2D((Camera2D){.zoom=1});
    draw_town(&game,&art);
    EndMode2D();
    Image frame = LoadImageFromScreen();
    EndDrawing();
    CHECK(frame.data);
    return frame;
}

static void glass(void)
{
    for (int rear = 0; rear < 2; ++rear) {
        int k = CONVENTION_HALL;
        Image mask = rear ? rear_light_mask(k,art.rear_masks[k]) : light_mask(k,art.masks[k]);
        CHECK(mask.data);
        CHECK(GetImageColor(mask,144,516).a > 140 && GetImageColor(mask,310,462).a > 140);
        CHECK((GetImageColor(mask,234,510).a > 140) == !rear);
        CHECK((GetImageColor(mask,253,502).a > 140) == !rear);
        CHECK(!GetImageColor(mask,248,523).a && !GetImageColor(mask,144,494).a);
        UnloadImage(mask);
    }
    CHECK(!art.glass[KRABS_LOCKER].id && !art.rear_glass[KRABS_LOCKER].id);
    CHECK(!art.glass[EMPTY_DUMPSTER].id);
}

static void sides(void)
{
    game.town.count = 1;
    for (size_t i = 0; i < sizeof frames/sizeof *frames; ++i) {
        int k = frames[i].kind;
        Object o = {k,16,16};
        game.town.objects[0] = o;
        for (int f = 0; f < (catalog_rotatable(k) ? 4 : 2); ++f) {
            game.town.flipped[0] = f;
            Image mask = f & 2 ? art.rear_masks[k] : art.masks[k];
            CHECK(mask.data && mask.width == frames[i].width && mask.height == frames[i].height);
            CHECK((f & 2 ? art.rear_shadow[k] : art.shadow[k]).id);
            game.sky_ticks = DAY;
            for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
                game.camera = (TownCamera){project(14,14),zoom};
                Rectangle b = object_box(&game,&art,o,f);
                CHECK(fabsf(b.width-zoom_scale(zoom)*catalog[k].width) < .01f);
                int hits = 0, misses = 0;
                for (int y = 3; y < mask.height; y += 15)
                    for (int x = 3; x < mask.width; x += 15) {
                        float u = (x+.5f)/mask.width;
                        Vector2 p = {b.x+b.width*(f & 1 ? 1-u : u), b.y+b.height*(y+.5f)/mask.height};
                        int hit = pick_object(&game,&art,p);
                        if (GetImageColor(mask,x,y).a >= 48) { CHECK(hit == 0); ++hits; }
                        else { CHECK(hit == -1); ++misses; }
                    }
                CHECK(hits && misses);
            }
            Shadows s;
            plan_shadows(&s,&game,&art);
            CHECK(s.count == 1 && s.casts[0].kind == k && s.casts[0].facing == f);
            Rectangle b = object_box(&game,&art,o,f);
            int x = k == CONVENTION_HALL ? 248 : k == KRABS_LOCKER ? 76 : 134;
            int y = k == CONVENTION_HALL ? 523 : k == KRABS_LOCKER ? 90 : 122;
            int screen_x = (int)(b.x+b.width*((f & 1 ? mask.width-1-x : x)+.5f)/mask.width);
            Image frame = capture();
            Color c = GetImageColor(frame,screen_x,(int)(b.y+b.height*(y+.5f)/mask.height));
            if (k == CONVENTION_HALL) CHECK(f & 2 ? c.g > c.r+60 : c.r > c.g+60);
            if (k == KRABS_LOCKER) CHECK(c.b > 180 && (f & 2 ? c.r < 110 : c.r > 110));
            if (k == EMPTY_DUMPSTER) CHECK(c.g > 120 && c.b > 120 && c.g > c.r);
            UnloadImage(frame);
            Vector2 foot;
            float range;
            CHECK(!light_source(&game,&art,o,0,f,&foot,&range));
            game.sky_ticks = NIGHT;
            CHECK((light_source(&game,&art,o,0,f,&foot,&range) > 0) == (k == CONVENTION_HALL));
            if (k == CONVENTION_HALL) {
                frame = capture();
                c = GetImageColor(frame,(int)(b.x+b.width*(f & 1 ? 191 : 144)/335),
                                  (int)(b.y+b.height*516/576));
                CHECK(c.r > 155 && c.g > 110 && c.r > c.b+60);
                UnloadImage(frame);
            }
        }
    }
}

// Put the locker directly in front of the hall, then behind it. The
// overlap should be blue or green regardless of insertion order.
static void overlap(void)
{
    game.sky_ticks = DAY;
    game.camera = (TownCamera){project(16,16),ZOOM_HOME};
    for (int front = 0; front < 2; ++front) {
        int n = front ? 18 : 14;
        for (int i = 0; i < 2; ++i) {
            game.town.count = 2;
            game.town.flipped[0] = game.town.flipped[1] = 0;
            game.town.objects[i] = (Object){KRABS_LOCKER,n,n};
            game.town.objects[1-i] = (Object){CONVENTION_HALL,15,15};
            Vector2 p = cell_screen(game.camera,n,n);
            p.x -= 12;
            p.y -= 46;
            CHECK(pick_object(&game,&art,p) == (front ? i : 1-i));
            Image image = capture();
            Color c = GetImageColor(image,(int)p.x,(int)p.y);
            CHECK(front ? c.b > c.g : c.g > c.b);
            UnloadImage(image);
        }
    }
}

int main(void)
{
    entrances();
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(VIEW_W,VIEW_H,"Navy render check");
    if (!IsWindowReady()) return 77;
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    game_init(&game);
    game.town = (Town){0};
    glass();
    sides();
    overlap();
    art_unload(&art);
    CloseWindow();
    return 0;
}
