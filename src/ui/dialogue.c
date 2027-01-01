#include "ui/widgets.h"
#include "render/outfit_art.h"
#include "dialogue.h"

#include <string.h>

enum { SPEECH_ROWS = 5, SPEECH_CHARS = 190 };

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
    if (who == KAREN_SPEAKER) {
        portrait = art->ui[UI_KAREN];
        // The packed OBB uses a power-of-two texture. Restore the 242:147 atlas crop.
        bounds = (Rectangle){74,515,192,117};
        name = "Karen";
    } else if (who == STAN_SPEAKER) {
        portrait = art->stan_portrait;
        bounds = (Rectangle){87,459,166,192};
        name = "Stan";
    } else if (who == TUNA_SPEAKER) {
        portrait = art->ui[UI_TALKING_TUNA];
        bounds = (Rectangle){74,532,192,100}; // 256:133 in portraits.json
        name = "Talking Tuna Fish";
    } else {
        portrait = resident_picture(art,&ui->game->day,who,line->face);
        // Restore the full figure proportions used in the task journal.
        float aspect = who == DAVE || who == JUDY || who == HARRY || who == PLANKTON || who == GENE ||
                       is_household(who) ? .5f :
                       who == PEARL ? 1.f : who == SANDY ? .97f :
                       who == BILL ? .36f : who == SQUIDWARD || who == SQUILLIAM ? .43f :
                       who == PATRICK ? .84f : .8f;
        bounds = picture_frame(art,who,portrait,(Rectangle){170-96*aspect,459,192*aspect,192});
        name = resident_names[who];
    }
    DrawTexturePro(portrait,(Rectangle){0,0,portrait.width,portrait.height},
                   bounds,(Vector2){0},0,WHITE);
    ui_plank(ui,(Rectangle){78,639,184,48});
    ui_text(ui,art->title,name,(Vector2){170,662},who == TUNA_SPEAKER ? 20 : 30,UI_HONEY);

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

    const char *advance = story_line(scene,index+1) ? "Next" : "Finish";
    ui_bar_button(ui,UI_GREEN,(Rectangle){994,523,198,66},NULL,(Action){ACT_TALK_NEXT,0},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){994,603,198,66},NULL,(Action){ACT_TALK_SKIP,0},true);
    ui_text(ui,ui->art->title,advance,(Vector2){1051,554},31,UI_CREAM);
    ui_key_chip(ui,"Enter",(Vector2){1141,554},30);
    ui_text(ui,ui->art->title,"Skip",(Vector2){1051,634},31,UI_CREAM);
    ui_key_chip(ui,"Esc",(Vector2){1141,634},30);
}

// Up to three centered rows of about the same length. The size shrinks if they need more.
void ui_sentence(const Ui *ui, const char *text, Rectangle box, float size, Color fill)
{
    if (!ui->draw) return;
    Font font = ui->art->body;
    char rows[SPEECH_ROWS][SPEECH_CHARS+1], even[SPEECH_ROWS][SPEECH_CHARS+1];
    int count = wrap(font,text,size,box.width,rows);
    while ((!count || count > 3 || count*size*1.08f > box.height) && size > 8)
        count = wrap(font,text,size -= 1,box.width,rows);
    for (float width = box.width-12; width > box.width/2 && wrap(font,text,size,width,even) == count; width -= 12)
        memcpy(rows,even,sizeof rows);
    Vector2 p = {box.x+box.width/2,box.y+box.height/2-(count-1)*size*.54f};
    for (int i = 0; i < count; ++i) ui_text(ui,font,rows[i],(Vector2){p.x,p.y+i*size*1.08f},size,fill);
}
