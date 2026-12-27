/* Pearl's four decorations, before the event owns any Story lots. */
#include "editor.h"
#include "render/lighting.h"
#include "render/shadows.h"
#include "ui/widgets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static const struct {
    int kind, cells, width, height;
} frames[] = {
    {SARDINE_COFFIN_1,2,204,124}, {SARDINE_COFFIN_2,2,198,123},
    {SARDINE_COFFIN_3,1,92,205}, {WAGON_WHEEL,1,127,113}
};
enum { PIECES = sizeof frames/sizeof *frames, DAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

static void moves(void)
{
    CHECK(!mars_decor(WITCH_CAULDRON) && !mars_decor(WAGON_WHEEL+1));
    for (int i = 0; i < PIECES; ++i) {
        int k = frames[i].kind, n = frames[i].cells;
        CHECK(mars_decor(k) && !halloween_kind(k));
        CHECK(!catalog_placeable(k) && catalog_flippable(k) && !catalog_rotatable(k));
        CHECK(footprints[k].w == n && footprints[k].h == 1);
        game_init(&game);
        game.mode = SANDBOX;
        game.town = (Town){0};
        game.day.kitchen.coins = 17;
        CHECK(town_place(&game.town,footprints,(Object){k,3,4},-1));
        CHECK(town_at(&game.town,footprints,(Cell){2+n,4}) == 0);
        game.selected = 0;
        editor_action(&game,(Action){ACT_MOVE,0});
        editor_action(&game,(Action){ACT_FLIP,0});
        CHECK(game.moving == 0 && game.preview_flipped == 1);
        game.preview = (Object){k,9,10};
        game.pinned = true;
        CHECK(town_path(&game.town,footprints,(Cell){9,9+n},true));
        CHECK(preview_result(&game) == PLACE_PATH);
        CHECK(town_path(&game.town,footprints,(Cell){9,9+n},false));
        CHECK(preview_result(&game) == PLACE_OK);
        editor_action(&game,(Action){ACT_CONFIRM,0});
        CHECK(game.tool == BROWSE && game.town.count == 1 && game.town.flipped[0] == 1);
        CHECK(town_at(&game.town,footprints,(Cell){9,9+n}) == 0);
        CHECK(town_at(&game.town,footprints,(Cell){3,4}) == -1);
        CHECK(game.day.kitchen.coins == 17);
        editor_action(&game,(Action){ACT_UNDO,0});
        CHECK(!game.town.flipped[0] && town_at(&game.town,footprints,(Cell){3,4}) == 0);
    }
}

static void masks(void)
{
    for (int i = 0; i < PIECES; ++i) {
        int k = frames[i].kind;
        Image src = LoadImage(TextFormat("assets/moves-in/%s",catalog[k].path)), mask = art.masks[k];
        CHECK(src.data && mask.data && mask.width == frames[i].width && mask.height == frames[i].height);
        CHECK(src.width == mask.width && src.height == mask.height);
        CHECK(art.shadow[k].id && catalog[k].shadow > 0 && !art.glass[k].id);
        // The long coffins face along +y in the atlas. Normalize before picking and drawing.
        for (int y = 0; y < mask.height; ++y)
            for (int x = 0; x < mask.width; ++x) {
                int u = frames[i].cells == 2 ? mask.width-1-x : x;
                bool strip = k == SARDINE_COFFIN_1 && u >= 173 && y < 4;
                CHECK(GetImageColor(mask,x,y).a == (strip ? 0 : GetImageColor(src,u,y).a));
            }
        UnloadImage(src);
    }
}

static Image capture(bool cards)
{
    BeginDrawing();
    ClearBackground(WHITE);
    BeginMode2D((Camera2D){.zoom=1});
    draw_town(&game,&art);
    if (cards) {
        Ui ui = {.game=&game,.art=&art,.draw=true};
        // Same fitted image, space and facing as neighborhood.c:storage_card.
        for (int i = 0; i < PIECES; ++i)
            ui_facing_image(&ui,frames[i].kind,game.town.flipped[i],(Rectangle){200+200*i,40,99,124},WHITE);
    }
    EndMode2D();
    Image img = LoadImageFromScreen();
    EndDrawing();
    CHECK(img.data);
    return img;
}

static void check_piece(int i, int facing, Image day, Image night)
{
    Object o = game.town.objects[i];
    int k = o.kind;
    Image mask = art.masks[k];
    Rectangle b = object_box(&game,&art,o,facing);
    CHECK(fabsf(b.width-zoom_scale(game.camera.zoom)*catalog[k].width) < .01f);
    Footprint f = town_footprint(&game.town,footprints,i);
    Vector2 center = cell_screen(game.camera,o.x+(f.w-1)*.5f,o.y+(f.h-1)*.5f);
    CHECK(fabsf(center.x-b.x-b.width*.5f) < .01f);
    CHECK(fabsf(center.y-b.y-b.height*catalog[k].anchor) < .01f);
    Vector2 foot;
    float range;
    CHECK(!light_source(&game,&art,o,0,facing,&foot,&range));
    float scale = fminf(99.f/mask.width,124.f/mask.height);
    int solid = 0, holes = 0, dimmed = 0, printed = 0;
    for (int y = 4; y < mask.height; y += 8)
        for (int x = 4; x < mask.width; x += 8) {
            float u = (x+.5f)/mask.width, v = (y+.5f)/mask.height;
            if (facing) u = 1-u;
            Vector2 p = {b.x+u*b.width,b.y+v*b.height};
            int alpha = GetImageColor(mask,x,y).a;
            CHECK(pick_object(&game,&art,p) == (alpha >= 48 ? i : -1));
            if (alpha < 48) ++holes;
            if (alpha < 240) continue;
            ++solid;
            Color a = GetImageColor(day,(int)p.x,(int)p.y), d = GetImageColor(night,(int)p.x,(int)p.y);
            if (a.r < 225 && d.r < a.r) ++dimmed;
            Color c = GetImageColor(day,(int)(249.5f+200*i+(u-.5f)*scale*mask.width),
                                    (int)(102+(v-.5f)*scale*mask.height));
            if (c.r < 225) ++printed;
        }
    CHECK(holes && solid && dimmed > solid/2 && printed > solid*9/10);
}

static void views(void)
{
    const int zoom[] = {ZOOM_MIN,ZOOM_HOME,ZOOM_MAX};
    for (int facing = 0; facing < 2; ++facing) {
        game.town = (Town){0};
        for (int i = 0; i < PIECES; ++i)
            CHECK(town_place_facing(&game.town,footprints,(Object){frames[i].kind,13+2*i,19-2*i},-1,facing));
        for (int z = 0; z < 3; ++z) {
            game.camera = (TownCamera){project(16,16),zoom[z]};
            game.sky_ticks = DAY;
            Shadows s;
            plan_shadows(&s,&game,&art);
            CHECK(s.count == PIECES);
            Image day = capture(true);
            game.sky_ticks = NIGHT;
            Image night = capture(false);
            for (int i = 0; i < PIECES; ++i) check_piece(i,facing,day,night);
            UnloadImage(day);
            UnloadImage(night);
        }
    }
}

static void overlap(void)
{
    // Both uprights cover the same pixel. Only the nearer one's brass handle is there.
    game.sky_ticks = DAY;
    game.camera = (TownCamera){project(16,16),ZOOM_MAX};
    for (int i = 0; i < 2; ++i) {
        game.town.count = 2;
        game.town.objects[i] = (Object){SARDINE_COFFIN_3,17,17};
        game.town.objects[1-i] = (Object){SARDINE_COFFIN_3,16,16};
        game.town.flipped[i] = 0;
        game.town.flipped[1-i] = 1;
        Rectangle b = object_box(&game,&art,game.town.objects[i],0);
        Vector2 p = {b.x+13*b.width/92,b.y+82*b.height/205};
        CHECK(pick_object(&game,&art,p) == i);
        Image img = capture(false);
        Color c = GetImageColor(img,(int)p.x,(int)p.y);
        CHECK(c.r > c.b+40);
        UnloadImage(img);
    }
}

int main(void)
{
    moves();
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(VIEW_W,VIEW_H,"Martian decoration checks");
    if (!IsWindowReady()) return 77;
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    game_init(&game);
    masks();
    views();
    overlap();
    art_unload(&art);
    CloseWindow();
    return 0;
}
