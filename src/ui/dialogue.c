#include "ui/widgets.h"
#include "render/outfit_art.h"
#include "dialogue.h"

#include <math.h>
#include <string.h>

enum { SPEECH_ROWS = 5, SPEECH_CHARS = 190 };

// Unpacked frame sizes from portraits.json. The OBB textures are squeezed
// to powers of two. Use the first pose for any expression without its own art.
typedef struct { UiImage image; int width, height; } Portrait;
static const struct {
    const char *name;
    Portrait poses[FACE_COUNT];
} speakers[SPEAKER_COUNT-RESIDENT_COUNT] = {
    [KAREN_SPEAKER-RESIDENT_COUNT] = {"Karen", {{UI_KAREN,242,147}}},
    [REALTOR_SPEAKER-RESIDENT_COUNT] = {"Ding Dong", {{UI_REALTOR,102,224}}},
    [COOK_SPEAKER-RESIDENT_COUNT] = {"Cook", {{UI_COOK,152,224}, [FACE_HAPPY]={UI_COOK_EXUBERANT,132,224}}},
    [CUSTOMER_SPEAKER-RESIDENT_COUNT] = {"Customer", {{UI_CUSTOMER,94,220},
                                                    [FACE_ANNOYED]={UI_CUSTOMER_DISGUSTED,112,216}}},
    [TUNA_SPEAKER-RESIDENT_COUNT] = {"Talking Tuna Fish", {{UI_TALKING_TUNA,256,133}}},
    [CRICKET_SPEAKER-RESIDENT_COUNT] = {"Cricket", {{UI_CRICKET,228,203}}},
    [MARTIAN_TV_SPEAKER-RESIDENT_COUNT] = {"Martian TV", {{UI_MARTIAN_TV,224,173}}},
    // The two reunion portraits use the full texture at the reviewed proportions.
    [IRON_EYE_SPEAKER-RESIDENT_COUNT] = {"Iron Eye", {{UI_IRON_EYE,132,192}}},
    [TORPEDO_BELLY_SPEAKER-RESIDENT_COUNT] = {"Torpedo Belly", {{UI_TORPEDO_BELLY,192,192}}},
};

static int wrap(Font font, const char *text, float size, float width,
                char rows[][SPEECH_CHARS+1])
{
    int count = 0;
    while (*text) {
        text += strspn(text," ");
        if (!*text) break;
        if (count == SPEECH_ROWS) return 0;
        char *row = rows[count++];
        int n = 0, space = 0;
        while (text[n] && n < SPEECH_CHARS) {
            if (text[n] == ' ') space = n;
            row[n] = text[n];
            row[n+1] = '\0';
            if (n && ui_measure(font,row,size).x > width) {
                // Split a word only when it cannot fit on a row by itself.
                if (space) n = space;
                break;
            }
            ++n;
        }
        row[n] = '\0';
        text += n;
    }
    return count;
}

static void speech(const Ui *ui, const StoryLine *line)
{
    const Art *art = ui->art;
    int who = line->who;
    Texture2D portrait;
    Rectangle bounds;
    const char *name;
    if (who >= RESIDENT_COUNT) {
        int i = who-RESIDENT_COUNT;
        Portrait p = speakers[i].poses[line->face];
        if (!p.width) p = speakers[i].poses[FACE_NORMAL];
        portrait = art->ui[p.image];
        float scale = 192.f / fmaxf(p.width,p.height);
        float w = p.width*scale, h = p.height*scale;
        float bottom = who == IRON_EYE_SPEAKER || who == TORPEDO_BELLY_SPEAKER ? 643 : 632;
        bounds = (Rectangle){170-w/2,bottom-h,w,h};
        name = speakers[i].name;
    } else {
        // The scripted disguises stay in the picture if the player changes clothes.
        int scene = ui->game->talk_scene;
        if (who == KRABS && (scene == TALK_NAVY_3616 || scene == TALK_NAVY_3617))
            portrait = outfit_picture(art,OUTFIT_NAVY);
        else if (who == PATRICK && (scene == TALK_MARS_3724 || scene == TALK_MARS_3728 || scene == TALK_MARS_3729))
            portrait = outfit_picture(art,OUTFIT_MARTIAN);
        else portrait = resident_picture(art,&ui->game->day,who,line->face);
        // Restore the full figure proportions used in the task journal.
        float aspect = who == DAVE || who == JUDY || who == HARRY || who == PLANKTON || who == GENE ||
                       is_household(who) ? .5f :
                       who == PEARL ? 1.f : who == SANDY ? .97f :
                       who == BILL ? .36f : who == SQUIDWARD || who == SQUILLIAM ? .43f :
                       who == PATRICK ? .84f : who == KEVIN ? .3f : who == REG ? .56f : .8f;
        bounds = picture_frame(art,who,portrait,(Rectangle){170-96*aspect,459,192*aspect,192});
        name = resident_names[who];
    }
    DrawTexturePro(portrait,(Rectangle){0,0,portrait.width,portrait.height},
                   bounds,(Vector2){0},0,WHITE);
    ui_plank(ui,(Rectangle){78,639,184,48});
    float title = who == TORPEDO_BELLY_SPEAKER ? 25 : 30;
    ui_text(ui,art->title,name,(Vector2){170,662},ui_fit(art->title,name,title,166),UI_HONEY);

    Rectangle box = {274,512,702,168};
    DrawRectangleRounded(box,.22f,12,UI_CREAM);
    DrawRectangleRoundedLinesEx(box,.22f,12,3,UI_BARK);
    char rows[SPEECH_ROWS][SPEECH_CHARS+1];
    float size = 28;
    int count = wrap(art->body,line->text,size,box.width-40,rows);
    while (!count && size > 12) {
        size -= 2;
        count = wrap(art->body,line->text,size,box.width-40,rows);
    }
    float y = box.y + (box.height-count*(size+2))/2;
    for (int i = 0; i < count; ++i) {
        ui_text_left(ui,art->body,rows[i],(Vector2){box.x+20,y},size,UI_INK);
        y += size+2;
    }
}

void dialogue_panel(Ui *ui)
{
    int scene = ui->game->talk_scene, index = ui->game->talk_index;
    const StoryLine *line = story_line(scene,index);
    if (!line) return;
    Rectangle panel = {64,490,1152,212};
    ui_block(ui,panel);
    ui_panel(ui,panel);
    if (ui->draw) speech(ui,line);

    const char *advance = story_has_next(&ui->game->day,scene,index) ? "Next" : "Finish";
    ui_bar_button(ui,UI_GREEN,(Rectangle){994,523,198,66},NULL,(Action){ACT_TALK_NEXT,0},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){994,603,198,66},NULL,(Action){ACT_TALK_SKIP,0},true);
    ui_text(ui,ui->art->title,advance,(Vector2){1051,554},31,UI_CREAM);
    ui_key_chip(ui,"Enter",(Vector2){1141,554},30);
    ui_text(ui,ui->art->title,"Skip",(Vector2){1051,634},31,UI_CREAM);
    ui_key_chip(ui,"Esc",(Vector2){1141,634},30);
}
