#include "ui/widgets.h"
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
            int bytes;
            GetCodepointNext(text+n,&bytes);
            if (n+bytes > SPEECH_CHARS) break;
            memcpy(row+n,text+n,bytes);
            row[n+bytes] = '\0';
            if (n && ui_measure(font,row,size).x > width) {
                // Split a word only when it cannot fit on a row by itself.
                if (space) n = space;
                break;
            }
            n += bytes;
        }
        row[n] = '\0';
        text += n;
    }
    return count;
}

void dialogue_speech(const Ui *ui, const StoryLine *line)
{
    const Art *art = ui->art;
    int who = line->who;
    Texture2D portrait;
    Rectangle bounds;
    const char *name;
    float title = 30;
    if (who == KAREN_SPEAKER) {
        portrait = art->ui[UI_KAREN];
        // The packed OBB uses a power-of-two texture. Restore the 242:147 atlas crop.
        bounds = (Rectangle){74,515,192,117};
        name = "Karen";
    } else if (who > KAREN_SPEAKER) {
        bounds = (Rectangle){74,459,192,192};
        switch (who) {
        case FORTUNE_TENT_SPEAKER:
            portrait = art->ui[UI_FORTUNE_TELLER];
            bounds = (Rectangle){86,451,168,192};
            name = "Fortune Teller";
            title = 23;
            break;
        case JENKINS_SPEAKER:
            portrait = art->ui[line->face == FACE_HAPPY ? UI_JENKINS_HAPPY : UI_JENKINS];
            bounds = (Rectangle){122,459,96,192};
            name = "Old Man Jenkins";
            title = 20;
            break;
        case ANGLER_SPEAKER:
            portrait = art->ui[UI_ANGLER];
            bounds = (Rectangle){170-96*.77f,459,192*.77f,192};
            name = "Angler Fish";
            title = 26;
            break;
        case SLASHER_SPEAKER:
            portrait = art->ui[UI_SLASHER];
            bounds = (Rectangle){170-96*.65f,459,192*.65f,192};
            name = "Slasher McGee";
            title = 22;
            break;
        case RUSTY_SPEAKER:
            portrait = art->rusty_portrait;
            bounds = (Rectangle){98,459,144,192};
            name = "Rusty Rickets";
            title = 24;
            break;
        case RYE_SPEAKER:
            portrait = art->ui[UI_RUSTY_ON_RYE];
            bounds = (Rectangle){90,548-80.f*portrait.height/portrait.width,160,160.f*portrait.height/portrait.width};
            name = "Rusty on Rye";
            title = 24;
            break;
        case CASPER_SPEAKER:
            portrait = art->cast->casper_portrait.texture;
            name = "Ghost";
            break;
        default: return;
        }
    } else if ((who == SPONGEBOB && line->portrait == PORTRAIT_SACRED_TEXT) ||
               (who == KRABS && line->portrait == PORTRAIT_KRABS_MONEYGRUBBING)) {
        // Both scripted full figures fit above the name plank, in any outfit.
        portrait = art->ui[who == KRABS ? UI_KRABS_MONEYGRUBBING : UI_SACRED_TEXT];
        bounds = (Rectangle){98,459,144,180};
        name = resident_names[who];
    } else {
        portrait = line->face == FACE_NORMAL ? art->people[who] : art->expressions[who][line->face-1];
        // Restore the full figure proportions used in the task journal.
        float aspect = who == DAVE || who == JUDY || who == HARRY || who == PLANKTON || who == GENE ||
                       is_household(who) ? .5f :
                       who == PEARL ? 1.f : who == SANDY ? .97f :
                       who == BILL ? .36f : who == SQUIDWARD || who == SQUILLIAM ? .43f :
                       who == PATRICK ? .84f : .8f;
        bounds = (Rectangle){170-96*aspect,459,192*aspect,192};
        name = resident_names[who];
    }
    DrawTexturePro(portrait,(Rectangle){0,0,portrait.width,who == CASPER_SPEAKER ? -portrait.height : portrait.height},
                   bounds,(Vector2){0},0,WHITE);
    ui_plank(ui,(Rectangle){78,639,184,48});
    ui_text(ui,art->title,name,(Vector2){170,662},title,UI_HONEY);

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
    if (ui->draw) dialogue_speech(ui,line);

    const char *advance = story_line(scene,index+1) ? "Next" : "Finish";
    ui_bar_button(ui,UI_GREEN,(Rectangle){994,523,198,66},NULL,(Action){ACT_TALK_NEXT,0},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){994,603,198,66},NULL,(Action){ACT_TALK_SKIP,0},true);
    ui_text(ui,ui->art->title,advance,(Vector2){1051,554},31,UI_CREAM);
    ui_key_chip(ui,"Enter",(Vector2){1141,554},30);
    ui_text(ui,ui->art->title,"Skip",(Vector2){1051,634},31,UI_CREAM);
    ui_key_chip(ui,"Esc",(Vector2){1141,634},30);
}
