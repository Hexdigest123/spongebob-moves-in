/* Check the textures, visible words and hit targets used by the real panel. */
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
static const StoryLine *line;
static const char *remaining;
static int faces, names, buttons, rows;
static bool next;

static bool martian(int scene, int page)
{
    return (scene == TALK_MARS_3724 && page == 2) ||
           (scene == TALK_MARS_3728 && (page == 1 || page == 8)) ||
           (scene == TALK_MARS_3729 && (page == 1 || page == 3 || page == 7 || page == 9 || page == 13));
}

static void record_portrait(Texture2D tex, Rectangle from, Rectangle to, Vector2 origin, float angle, Color tint)
{
    int who = line->who;
    CHECK(tex.id && from.x == 0 && from.y == 0 && from.width == tex.width && from.height == tex.height);
    CHECK(to.x >= 60 && to.x+to.width <= 274 && to.y >= 430 && to.y+to.height <= 652);
    CHECK(fabsf(to.x+to.width/2-170) < .01f);
    if (who == MARTIAN_TV_SPEAKER) {
        CHECK(tex.id == art.ui[UI_MARTIAN_TV].id && tex.width == 256 && tex.height == 128);
        CHECK(to.width == 192 && fabsf(to.height-192.f*173/224) < .01f);
        CHECK(fabsf(to.y+to.height-632) < .01f);
    } else if (who == KAREN_SPEAKER) CHECK(tex.id == art.ui[UI_KAREN].id);
    else if (who == IRON_EYE_SPEAKER) CHECK(tex.id == art.ui[UI_IRON_EYE].id);
    else if (who == TORPEDO_BELLY_SPEAKER) CHECK(tex.id == art.ui[UI_TORPEDO_BELLY].id);
    else if (martian(game.talk_scene,game.talk_index+1)) {
        CHECK(who == PATRICK && tex.id == outfit_picture(&art,OUTFIT_MARTIAN).id);
        CHECK(tex.width == 144 && tex.height == 201 && fabsf(to.width-to.height*144/201) < .01f);
    } else {
        CHECK(who < RESIDENT_COUNT && tex.id == resident_picture(&art,&game.day,who,line->face).id);
    }
    ++faces;
    DrawTexturePro(tex,from,to,origin,angle,tint);
}

static void label(const Ui *ui, Font font, const char *text, Vector2 at, float size, Color ink)
{
    if (at.x == 170) {
        int who = line->who;
        const char *name = who == MARTIAN_TV_SPEAKER ? "Martian TV" :
                           who == TORPEDO_BELLY_SPEAKER ? "Torpedo Belly" :
                           who == IRON_EYE_SPEAKER ? "Iron Eye" :
                           who == KAREN_SPEAKER ? "Karen" : resident_names[who];
        CHECK(!strcmp(text,name) && size >= 24 && ui_measure(font,name,size).x <= 166.1f);
        ++names;
    } else {
        CHECK(!strcmp(text,at.y == 554 ? (next ? "Next" : "Finish") : "Skip"));
        ++buttons;
    }
    ui_text(ui,font,text,at,size,ink);
}

static void row(const Ui *ui, Font font, const char *text, Vector2 at, float size, Color ink)
{
    CHECK(*text && size == 28 && at.x >= 294 && at.x+ui_measure(font,text,size).x <= 956.1f);
    CHECK(at.y >= 512 && at.y+size+2 <= 680);
    remaining += strspn(remaining," ");
    CHECK(!strncmp(remaining,text,strlen(text)));
    remaining += strlen(text);
    ++rows;
    ui_text_left(ui,font,text,at,size,ink);
}

#define DrawTexturePro record_portrait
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
    line = story_line(scene,index);
    next = story_line(scene,index+1) != NULL;
    remaining = line->text;
    faces = names = buttons = rows = 0;
    BeginTextureMode(target);
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.zoom=view.scale});
    menus(&game,&art,true);
    EndMode2D();
    EndTextureMode();
    CHECK(faces == 1 && names == 1 && buttons == 2 && rows > 0 && rows <= 4 && !*remaining);
    CHECK(hit(view,62,64).type == ACT_BLOCK && hit(view,170,580).type == ACT_BLOCK);
    Action skip = hit(view,1092,633);
    CHECK(skip.type == ACT_TALK_SKIP);
    editor_action(&game,skip);
    CHECK(game.panel == NO_PANEL && game.talk_pause == 150);
    game.panel = TALK_PANEL;
    game.talk_pause = 0;
    Action advance = hit(view,1092,554);
    CHECK(advance.type == ACT_TALK_NEXT);
    editor_action(&game,advance);
    if (next) CHECK(game.panel == TALK_PANEL && game.talk_index == index+1);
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
    int count = 0, disguises = 0;
    for (int s = TALK_MARS_3700; s <= TALK_MARS_3730; ++s) {
        for (int i = 0; story_line(s,i); ++i) {
            int who = story_line(s,i)->who;
            page(target,view,s,i);
            ++count;
            if (martian(s,i+1)) ++disguises;
            for (int z = 0; z < OUTFIT_COUNT; ++z) {
                if (outfit_defs[z].who != who) continue;
                if (!outfit_owned(&game.day,z)) CHECK(outfit_earn(&game.day,z));
                CHECK(outfit_wear(&game.day,who,z));
                page(target,view,s,i);
                CHECK(outfit_wear(&game.day,who,-1));
            }
        }
    }
    CHECK(count == 123 && disguises == 8);
    UnloadRenderTexture(target);
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(VIEW_W,VIEW_H,"Martian broadcast");
    if (!IsWindowReady()) return 77;
    CHECK(IsWindowHidden() && art_load(&art));
    render(2);
    render(1);
    art_unload(&art);
    CloseWindow();
    return 0;
}
