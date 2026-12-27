/* Render every Navy line at both window sizes. Observe the actual draw calls
 * so a clipped line or an unintended change of clothes fails the test. */
#include "dialogue.h"
#include "editor.h"
#include "render/outfit_art.h"
#include "ui/widgets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static int faces, labels, lines;

static void face(Texture2D tex, Rectangle from, Rectangle to, Vector2 origin, float angle, Color tint)
{
    int scene = game.talk_scene;
    const StoryLine *line = story_line(scene,game.talk_index);
    int who = line->who;
    CHECK(tex.id && from.width == tex.width && from.height == tex.height);
    CHECK(to.x >= 60 && to.x+to.width <= 274 && to.y >= 430 && to.y+to.height <= 652);
    if (who == IRON_EYE_SPEAKER || who == TORPEDO_BELLY_SPEAKER) {
        bool iron = who == IRON_EYE_SPEAKER;
        CHECK(tex.id == art.ui[iron ? UI_IRON_EYE : UI_TORPEDO_BELLY].id);
        CHECK(tex.width == (iron ? 128 : 256) && tex.height == 256);
        CHECK(to.x == (iron ? 104 : 74) && to.y == 451 && to.width == (iron ? 132 : 192) && to.height == 192);
    } else {
        int outfit = outfit_worn(&game.day,who);
        if (who == KRABS && (scene == TALK_NAVY_3616 || scene == TALK_NAVY_3617))
            outfit = OUTFIT_NAVY;
        if (outfit >= 0) {
            CHECK(tex.id != art.people[who].id);
            CHECK(fabsf(to.width-to.height*tex.width/tex.height) < .01f);
            if (outfit == OUTFIT_NAVY) CHECK(tex.id == outfit_picture(&art,outfit).id);
        } else CHECK(tex.id == resident_picture(&art,&game.day,who,line->face).id);
    }
    ++faces;
    DrawTexturePro(tex,from,to,origin,angle,tint);
}

static void label(const Ui *ui, Font font, const char *text, Vector2 at, float size, Color ink)
{
    if (at.x == 170) {
        int who = story_line(game.talk_scene,game.talk_index)->who;
        const char *name = who == IRON_EYE_SPEAKER ? "Iron Eye" :
                           who == TORPEDO_BELLY_SPEAKER ? "Torpedo Belly" : resident_names[who];
        CHECK(!strcmp(text,name) && ui_measure(font,name,size).x <= 166.1f && size >= 24);
        ++labels;
    }
    ui_text(ui,font,text,at,size,ink);
}

static void row(const Ui *ui, Font font, const char *text, Vector2 at, float size, Color ink)
{
    CHECK(*text && size == 28 && at.x >= 294 && at.x+ui_measure(font,text,size).x <= 956.1f);
    CHECK(at.y >= 512 && at.y+size+2 <= 680);
    ++lines;
    ui_text_left(ui,font,text,at,size,ink);
}

#define DrawTexturePro face
#define ui_text label
#define ui_text_left row
#include "ui/dialogue.c"
#undef ui_text_left
#undef ui_text
#undef DrawTexturePro

static Action hit(Viewport view, float x, float y)
{
    game.pointer = viewport_pointer(view,(Vector2){floorf(x*view.scale),floorf(y*view.scale)});
    return menus(&game,&art,false);
}

static void page(RenderTexture2D target, Viewport view, int scene, int index)
{
    FirstDay before = game.day;
    game.panel = TALK_PANEL;
    game.talk_scene = scene;
    game.talk_index = index;
    game.talk_pause = 0;
    faces = labels = lines = 0;
    BeginTextureMode(target);
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.zoom=view.scale});
    menus(&game,&art,true);
    EndMode2D();
    EndTextureMode();
    CHECK(faces == 1 && labels == 1 && lines > 0 && lines <= 4);
    CHECK(hit(view,62,64).type == ACT_BLOCK);
    CHECK(hit(view,1092,633).type == ACT_TALK_SKIP);
    Action button = hit(view,1092,554);
    CHECK(button.type == ACT_TALK_NEXT);
    editor_action(&game,button);
    if (story_line(scene,index+1)) CHECK(game.panel == TALK_PANEL && game.talk_index == index+1);
    else CHECK(game.panel == NO_PANEL && game.talk_pause == 150);
    CHECK(!memcmp(&before,&game.day,sizeof before));
}

static void render(int divisor)
{
    int width = VIEW_W/divisor, height = VIEW_H/divisor;
    Viewport view = viewport_fit(width,height);
    RenderTexture2D target = LoadRenderTexture(width,height);
    CHECK(target.id);
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    int pages = 0;
    for (int s = TALK_NAVY_3600; s <= TALK_NAVY_3617; ++s) {
        for (int i = 0; story_line(s,i); ++i) {
            page(target,view,s,i);
            ++pages;
            int who = story_line(s,i)->who;
            for (int z = 0; z < OUTFIT_COUNT; ++z) {
                if (outfit_defs[z].who != who) continue;
                if (!outfit_owned(&game.day,z)) CHECK(outfit_earn(&game.day,z));
                CHECK(outfit_wear(&game.day,who,z));
                page(target,view,s,i);
                CHECK(outfit_wear(&game.day,who,-1));
            }
        }
    }
    CHECK(pages == 72);
    UnloadRenderTexture(target);
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(VIEW_W,VIEW_H,"Navy conversations");
    if (!IsWindowReady()) return 77;
    CHECK(IsWindowHidden() && art_load(&art));
    render(2);
    render(1);
    art_unload(&art);
    CloseWindow();
    return 0;
}
