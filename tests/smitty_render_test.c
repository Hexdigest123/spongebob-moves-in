/* HEX-793. Drive only in-memory fixtures; a trial kind cannot enter a save. */
#include "editor.h"
#include "render/lighting.h"
#include "render/smitty.h"
#include "render/shadows.h"
#include "ui/widgets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { UP, PRESS, HOLD, RELEASE };
static int mouse;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && mouse == PRESS)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (mouse == PRESS || mouse == HOLD))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && mouse == RELEASE)
#define IsKeyPressed(k) false
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) false
#define GetMouseWheelMove() 0
#include "platform/input.c"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
enum { DAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

static void stage(void)
{
    game_init(&game);
    game.town = (Town){0};
    game.camera = (TownCamera){project(16,16),ZOOM_MAX};
    game.sky_ticks = DAY;
    day_init(&game.day);
    game.day.sectors = 0xffff;
    game.walkers[KRABS] = (Walker){.position={1,1},.cell={1,1},.rest=1000};
}

static void add(int kind, int x, int y, int facing)
{
    CHECK(town_place_facing(&game.town,footprints,(Object){kind,x,y},-1,facing));
}

static void isolation(void)
{
    const char *path = "smitty-test.town1";
    CHECK(footprints[SMITTY_COFFIN].w == 1 && footprints[SMITTY_COFFIN].h == 1);
    CHECK(!catalog_placeable(SMITTY_COFFIN) && catalog_flippable(SMITTY_COFFIN));
    CHECK(!catalog_rotatable(SMITTY_COFFIN) && decor_lot(SMITTY_COFFIN) < 0);
    CHECK(!halloween_kind(SMITTY_COFFIN) && !mars_decor(SMITTY_COFFIN));
    stage();
    editor_action(&game,(Action){ACT_PICK,SMITTY_COFFIN});
    CHECK(game.tool == BROWSE);
    add(BENCH,6,7,0);
    CHECK(town_save(&game.town,path));
    add(SMITTY_COFFIN,16,16,0);
    CHECK(smitty_open(&game,1));
    CHECK(!town_save(&game.town,path));
    game.town.flipped[1] = 1;
    CHECK(!town_save(&game.town,path));
    game_init(&game);
    CHECK(town_load(&game.town,footprints,path));
    CHECK(game.town.count == 1 && game.town.objects[0].kind == BENCH);
    CHECK(!game.smitty[0].until && !game.smitty[1].until);
    // Even an otherwise valid layout cannot import the trial kind.
    FILE *f = fopen(path,"wb");
    CHECK(f && fprintf(f,"BBTOWN 1\nobjects 1\n%d 16 16\n",SMITTY_COFFIN) > 0);
    for (int y = 0; y < TOWN_SIZE; ++y) {
        for (int x = 0; x < TOWN_SIZE; ++x) fputc('.',f);
        fputc('\n',f);
    }
    CHECK(fputs("end\n",f) >= 0 && !fclose(f));
    CHECK(!town_load(&game.town,footprints,path) && game.town.objects[0].kind == BENCH);
    CHECK(!remove(path));
}

static void input(Vector2 at, int phase)
{
    mouse = phase;
    game.pointer = at;
    editor_update(&game,&art,1.f/60);
    mouse = UP;
}

static void click(Vector2 at)
{
    input(at,PRESS);
    input(at,RELEASE);
}

static SmittyPose *current(int i)
{
    return smitty_pose(&game,&art,game.town.objects[i]);
}

static void playback(void)
{
    stage();
    add(SMITTY_COFFIN,16,16,0);
    add(SMITTY_COFFIN,19,13,1);
    const Vector2 a = {640,280}, b = {1024,280};
    input(a,PRESS);
    for (int i = 0; i < 30; ++i) input((Vector2){654,280},HOLD);
    CHECK(game.panning);
    input(a,RELEASE);
    CHECK(!game.smitty[0].until && !game.smitty[1].until);
    game.camera.center = project(16,16);
    FirstDay before = game.day;
    Town lots = game.town;
    click(a);
    CHECK(game.selected == 0 && game.smitty[0].until == 90 && !game.smitty[1].until);
    for (int f = 1; f <= 130; ++f) {
        CHECK(sim_advance(&game.clock,1./30,false) == 1);
        pose_smitty(&game,&art);
        if (f == 18) click(a); // A second click cannot rewind the first.
        if (f == 27) {
            click(b);
            CHECK(game.selected == 1 && game.smitty[1].until == 117);
        }
        if (f == 44) {
            CHECK(current(0) != current(1));
            editor_action(&game,(Action){ACT_PAUSE,0});
            CHECK(game.panel == PAUSE_PANEL);
            CHECK(!sim_advance(&game.clock,9,true));
            editor_action(&game,(Action){ACT_CLOSE,0});
            CHECK(game.panel == NO_PANEL);
        }
        if (f == 49) {
            game.mode = STORY;
            editor_action(&game,(Action){ACT_SPEED,0});
            CHECK(game.fast);
        }
        if (f < 90) CHECK(current(0) && current(0)->tick == f);
        else CHECK(!current(0));
        if (f > 27 && f < 117) CHECK(current(1) && current(1)->tick == f-27);
        else CHECK(!current(1));
    }
    CHECK(!game.dirty && !memcmp(&before,&game.day,sizeof before) && !memcmp(&lots,&game.town,sizeof lots));
    click(a);
    CHECK(game.smitty[0].until == 220);
}

static void moving(void)
{
    stage();
    add(SMITTY_COFFIN,16,16,0);
    add(SMITTY_COFFIN,19,13,1);
    CHECK(town_path(&game.town,footprints,(Cell){15,15},true));
    CHECK(smitty_open(&game,0));
    game.clock.ticks = 10;
    CHECK(smitty_open(&game,1));
    game.clock.ticks = 45;
    game.selected = 0;
    editor_action(&game,(Action){ACT_MOVE,0});
    editor_action(&game,(Action){ACT_FLIP,0});
    CHECK(game.moving == 0 && game.preview_flipped == 1);
    game.pinned = true;
    game.preview = (Object){SMITTY_COFFIN,15,15};
    CHECK(preview_result(&game) == PLACE_PATH);
    game.preview = game.town.objects[1];
    CHECK(preview_result(&game) == PLACE_OCCUPIED);
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.moving == 0 && game.town.objects[0].x == 16);
    game.preview = (Object){SMITTY_COFFIN,14,18};
    pose_smitty(&game,&art);
    CHECK(current(0)->facing == 1 && current(0)->tick == 45 && current(1)->tick == 35);
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.tool == BROWSE && game.town.objects[0].x == 14 && game.town.flipped[0]);
    CHECK(current(0)->tick == 45 && current(1)->tick == 35);
    editor_action(&game,(Action){ACT_UNDO,0});
    pose_smitty(&game,&art);
    CHECK(game.town.objects[0].x == 16 && !current(0)->facing && current(0)->tick == 45);
    game.selected = 0;
    editor_action(&game,(Action){ACT_REMOVE,0});
    CHECK(game.town.count == 1 && current(0)->tick == 35);
    editor_action(&game,(Action){ACT_UNDO,0});
    CHECK(!current(0) && current(1)->tick == 35);
}

static Image picture(void)
{
    pose_smitty(&game,&art);
    if (game.mode == STORY) pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(WHITE);
    draw_town(&game,&art);
    Image img = LoadImageFromScreen();
    EndDrawing();
    CHECK(img.data);
    return img;
}

static void silhouettes(void)
{
    for (int facing = 0; facing < 2; ++facing) {
        stage();
        add(SMITTY_COFFIN,16,16,facing);
        CHECK(smitty_open(&game,0));
        Object o = game.town.objects[0];
        for (int tick = 0; tick <= 90; ++tick) {
            game.clock.ticks = tick;
            pose_smitty(&game,&art);
            Image m = *object_mask(&game,&art,o,facing);
            CHECK(m.data && m.width == 768 && m.height == 576);
            Rectangle bounds = GetImageAlphaBorder(m,.1f);
            CHECK(bounds.x > 0 && bounds.y > 0 && bounds.x+bounds.width < m.width &&
                  bounds.y+bounds.height < m.height);
            if (tick == 0 || tick == 90) CHECK(GetImageColor(m,376,240).r > 120 && bounds.width < 325);
            if (tick == 20 || tick == 21 || tick == 77 || tick == 78) {
                CHECK(GetImageColor(m,524,240).a && !GetImageColor(m,600,240).a);
            }
            if (tick == 44 || tick == 60) CHECK(bounds.width > 520 && GetImageColor(m,600,240).r < 100);
            if (tick == 53) CHECK(bounds.width > 445 && bounds.width < 465);
            if (tick%10 && tick != 44 && tick != 21 && tick != 77) continue;
            const int zoom[] = {ZOOM_MIN,ZOOM_HOME,ZOOM_MAX};
            for (int z = 0; z < 3; ++z) {
                game.camera.zoom = zoom[z];
                Rectangle b = object_box(&game,&art,o,facing);
                for (int y = 7; y < m.height; y += 37) {
                    for (int x = 9; x < m.width; x += 39) {
                        float u = (x+.5f)/m.width;
                        Vector2 p = {b.x+b.width*(facing ? 1-u : u),b.y+b.height*(y+.5f)/m.height};
                        CHECK(pick_object(&game,&art,p) == (GetImageColor(m,x,y).a >= 48 ? 0 : -1));
                    }
                }
            }
        }
    }
}

static void overlap(void)
{
    for (int facing = 0; facing < 2; ++facing) for (int i = 0; i < 2; ++i) {
        stage();
        if (!i) add(SMITTY_COFFIN,16,16,facing);
        add(SARDINE_COFFIN_3,16-facing,15+facing,0);
        if (i) add(SMITTY_COFFIN,16,16,facing);
        Vector2 p = {640+(facing ? -72 : 72),272};
        CHECK(pick_object(&game,&art,p) == 1-i);
        click(p);
        CHECK(game.selected == 1-i && !game.smitty[0].until);
        CHECK(smitty_open(&game,i));
        game.clock.ticks = 44;
        pose_smitty(&game,&art);
        CHECK(pick_object(&game,&art,p) == i);
        click(p);
        CHECK(game.selected == i);
        game.clock.ticks = 90;
        CHECK(pick_object(&game,&art,p) == 1-i);
    }
}

static void street(void)
{
    stage();
    add(SMITTY_COFFIN,16,16,0);
    add(JACK_LANTERN,15,18,0);
    CHECK(smitty_open(&game,0));
    game.clock.ticks = 44;
    Image day = picture();
    game.sky_ticks = NIGHT;
    Image night = picture();
    Shadows s;
    for (int k = 0; k < 2; ++k) {
        game.sky_ticks = k ? NIGHT : DAY;
        plan_shadows(&s,&game,&art);
        CHECK(s.count && s.casts[0].kind == SMITTY_COFFIN && s.casts[0].pose == &current(0)->sheet.texture);
    }
    CHECK(!art.glass[SMITTY_COFFIN].id);
    CHECK(GetImageColor(day,715,272).r > GetImageColor(night,715,272).r+15);
    UnloadImage(night);
    // Same screen column: the rear walker disappears behind the body,
    // and the nearer one covers it. Compare only the opaque interior.
    game.sky_ticks = DAY;
    game.mode = STORY;
    for (int front = 0; front <= 1; ++front) {
        int c = front ? 17 : 15;
        game.walkers[KRABS].position = (Vector2){c,c};
        game.walkers[KRABS].cell = (Cell){c,c};
        Image img = picture();
        int changed = 0;
        for (int y = 245; y < 334; ++y) for (int x = 622; x < 659; ++x) {
            Color a = GetImageColor(img,x,y), b = GetImageColor(day,x,y);
            if (abs(a.r-b.r)+abs(a.g-b.g)+abs(a.b-b.b) > 30) ++changed;
        }
        CHECK(front ? changed > 100 : changed < 10);
        UnloadImage(img);
    }
    UnloadImage(day);
}

int main(void)
{
    isolation();
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(VIEW_W,VIEW_H,"Coffin test");
    if (!IsWindowReady()) return 77;
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    playback();
    moving();
    silhouettes();
    overlap();
    street();
    art_unload(&art);
    CloseWindow();
    return 0;
}
