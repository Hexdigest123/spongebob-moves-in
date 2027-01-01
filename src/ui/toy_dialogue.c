#include "ui/toy_dialogue.h"

#include "render/outfit_art.h"
#include "ui/widgets.h"

#include <math.h>
#include <string.h>

// Restore the atlas proportions of power-of-two exports. Both missing Santa
// icons use one sleigh. Fran and the worker take the host pose's own dimensions.
ToyPortrait toy_portrait(const Game *game, const Art *art, const ToyPortraits *guest, ToyRole role)
{
    static const struct { float aspect; const char *pose; } roles[TOY_ROLES] = {
        [TOY_PATCHY_EXCITED] = {127.f/259,"Excited"},
        [TOY_PATCHY_NEUTRAL] = {130.f/259,"Neutral"},
        [TOY_POTTY_BORED] = {156.f/163,"Bored"},
        [TOY_POTTY_EXCITED] = {187.f/170,"Excited"},
        [TOY_SANTA] = {229.f/209,"Sleigh"},
        [TOY_FRAN_DIALOGUE] = {0,"Dialogue"},
        [TOY_ELF_ANGRY] = {0,"Angry elf"},
        [TOY_CITIZEN] = {112.f/216,"Happy"},
        [TOY_MECHA] = {234.f/212,"Robot"},
        [TOY_BOB_DETERMINED] = {182.f/220,"Determined"},
        [TOY_BOB_CURIOUS] = {142.f/210,"Quizzical"},
        [TOY_BOB_HAPPY] = {144.f/214,"Happy"},
        [TOY_BOB_MAD] = {148.f/222,"Mad"},
        [TOY_BOB] = {133.f/202,"Usual clothes"},
        [TOY_KRABS_STERN] = {180.f/224,"Stern"},
        [TOY_KRABS_MONEY] = {126.f/224,"Moneygrubbing"},
        [TOY_STAN_DIALOGUE] = {174.f/168,"Stan"},
        [TOY_JUDY_MAD] = {98.f/218,"Mad"},
        [TOY_BILL_MAD] = {82.f/222,"Mad"}
    };
    if ((unsigned)role >= TOY_ROLES) return (ToyPortrait){0};
    if (role == TOY_SANTA_NEUTRAL) role = TOY_SANTA;
    if (role == TOY_BOB_JERKTONIUM) role = TOY_BOB_CURIOUS;
    float aspect = roles[role].aspect;
    Texture2D image = guest ? guest->pose[role] : (Texture2D){0};
    // Only the ordinary portrait tracks the wardrobe. A costume's default
    // smile must not displace a scripted expression or the impostor.
    if (role == TOY_BOB) {
        image = resident_picture(art,&game->day,SPONGEBOB,FACE_NORMAL);
        aspect = picture_frame(art,SPONGEBOB,image,(Rectangle){0,0,aspect,1}).width;
    } else if (!image.id) {
        switch (role) {
        case TOY_STAN_DIALOGUE: image = art->stan_figure; break;
        case TOY_JUDY_MAD: image = art->expressions[JUDY][FACE_ANNOYED-1]; break;
        case TOY_BILL_MAD: image = art->expressions[BILL][FACE_ANNOYED-1]; break;
        case TOY_BOB_HAPPY: image = art->expressions[SPONGEBOB][FACE_HAPPY-1]; break;
        case TOY_BOB_CURIOUS: image = art->expressions[SPONGEBOB][FACE_CURIOUS-1]; break;
        case TOY_BOB_MAD: image = art->expressions[SPONGEBOB][FACE_ANNOYED-1]; break;
        default: break;
        }
    }
    if (!aspect && image.height) aspect = (float)image.width/image.height;
    return (ToyPortrait){image,aspect,image.id && aspect > 0 ? NULL : roles[role].pose};
}

static void speaker(const Ui *ui, const ToyPortraits *guest, ToyRole role)
{
    ToyPortrait p = toy_portrait(ui->game,ui->art,guest,role);
    Font title = ui->art->title;
    if (p.placeholder) {
        ui_text(ui,title,"Stand-in",(Vector2){154,466},30,UI_CREAM);
        ui_text(ui,title,p.placeholder,(Vector2){154,506},ui_fit(title,p.placeholder,32,214),UI_AQUA);
    } else {
        float h = fminf(238,218/p.aspect), w = p.aspect*h;
        bool target = role == TOY_FRAN_DIALOGUE || role == TOY_ELF_ANGRY;
        Rectangle from = {0,0,p.image.width,target ? -p.image.height : p.image.height};
        if (target) BeginShaderMode(ui->art->cast->resolve);
        DrawTexturePro(p.image,from,(Rectangle){154-w/2,482-h/2,w,h},(Vector2){0},0,WHITE);
        if (target) EndShaderMode();
    }
    const char *name = toy_speakers[role].name;
    ui_plank(ui,(Rectangle){40,618,228,62});
    ui_text(ui,title,name,(Vector2){154,648},ui_fit(title,name,35,206),UI_HONEY);
}

enum { MAX_ROWS = 8, MAX_BYTES = 224 };
typedef struct { char text[MAX_BYTES]; float y; } Row;
static const Rectangle paper = {280,350,954,256};

// Single bars are the supplied line breaks, doubles a pause. The four
// consecutive bars in 745 leave two more blank lines on that same page.
static int split(Font font, const char *text, int size, Row rows[MAX_ROWS])
{
    int count = 0;
    float y = 0;
    while (*text) {
        if (count == MAX_ROWS) return 0;
        Row *row = &rows[count++];
        size_t n = strcspn(text,"|");
        if (!n || n >= MAX_BYTES) return 0;
        memcpy(row->text,text,n);
        row->text[n] = '\0';
        float width = ui_measure(font,row->text,size).x, limit = paper.width-48;
        // Share a short overrun across two rows instead of leaving a word alone.
        if (width > limit && width < limit*1.45f) limit = width*.6f;
        while (width > limit) {
            char *space = strrchr(row->text,' ');
            if (!space) return 0;
            *space = '\0';
            n = space-row->text;
            width = ui_measure(font,row->text,size).x;
        }
        row->y = y;
        y += size+3;
        text += n;
        size_t bars = strspn(text,"|");
        if (bars >= 2) y += 9+(bars-2)*(size+3);
        text += bars+strspn(text+bars," ");
    }
    if (y > paper.height-20) return 0;
    float top = roundf(paper.y+(paper.height-y)/2);
    for (int i = 0; i < count; ++i) rows[i].y += top;
    return count;
}

static void speech(const Ui *ui, const char *text)
{
    DrawRectangleRounded(paper,.17f,12,UI_CREAM);
    DrawRectangleRoundedLinesEx(paper,.17f,12,3,UI_BARK);
    Row rows[MAX_ROWS];
    for (int size = 36; size >= 24; size -= 2) {
        int n = split(ui->art->body,text,size,rows);
        if (!n) continue;
        for (int i = 0; i < n; ++i)
            ui_text_left(ui,ui->art->body,rows[i].text,(Vector2){paper.x+24,rows[i].y},size,UI_INK);
        return;
    }
}

// A preview never pays. At the next opening show the earned right even
// when the wallet or decoration store is full.
static void awards(const Ui *ui, const ToyQuests *q, const ToyGroup *group)
{
    float y = 20;
    for (int i = 0; i < TOY_EPISODES; ++i) {
        const ToyEpisode *e = &toy_episodes[i];
        bool earned = (q->earned & (1 << i)) && q->reading == e->finish_row+1;
        if (!earned && group->last+1 != e->start_row) continue;
        ui_plank(ui,(Rectangle){192,y,896,94});
        ui_text(ui,ui->art->title,toy_captions[i].title,(Vector2){640,y+25},34,UI_CREAM);
        const char *label = TextFormat("%s: %d XP, %d coins and %s",earned ? "Earned" : "Episode reward",
                                       e->xp,e->coins,toy_captions[i].decoration);
        ui_text(ui,ui->art->title,label,(Vector2){640,y+65},30,earned ? UI_KELP : UI_HONEY);
        y += 104;
    }
}

void toy_objective(const ToyQuests *q, const Game *game, const Art *art)
{
    if (q->phase != TOY_ACTIVE || q->reading || q->line) return;
    const ToyInstruction *task = toy_instruction(q->goal);
    if (!task) return;
    Ui ui = {.game=game,.art=art,.draw=true};
    int steps = task->steps[2] ? 3 : task->steps[1] ? 2 : 1;
    ui_plank(&ui,(Rectangle){172,18,936,24+steps*40});
    for (int i = 0; i < steps; ++i)
        ui_text(&ui,art->title,task->steps[i],(Vector2){640,49+40*i},32,UI_CREAM);
}

Action toy_dialogue_panel(const ToyQuests *q, const Game *game, const Art *art,
                          const ToyPortraits *guest, bool draw)
{
    int row = q->reading;
    const ToyLine *line = toy_line(row);
    if (!line) return (Action){0};
    const ToyGroup *group = toy_group(row);
    Ui ui = {.game=game,.art=art,.draw=draw,.live=true,.act={ACT_BLOCK,0}};
    if (draw) {
        ui_dim(&ui);
        ui_panel(&ui,(Rectangle){20,330,1240,372});
        speaker(&ui,guest,line->role);
        speech(&ui,line->text);
        awards(&ui,q,group);
        const char *page = TextFormat("%d / %d",row-group->first+1,group->last-group->first+1);
        ui_text(&ui,art->title,page,(Vector2){352,648},30,UI_CREAM);
    }
    ui_bar_button(&ui,UI_BLUE,(Rectangle){756,612,224,76},NULL,(Action){ACT_TALK_SKIP,row},true);
    ui_bar_button(&ui,UI_GREEN,(Rectangle){990,612,246,76},NULL,(Action){ACT_TALK_NEXT,row},true);
    if (draw) {
        ui_text(&ui,art->title,"Skip",(Vector2){830,648},34,UI_CREAM);
        ui_key_chip(&ui,"Esc",(Vector2){918,648},36);
        ui_text(&ui,art->title,row == group->last ? "Finish" : "Next",(Vector2){1062,648},34,UI_CREAM);
        ui_key_chip(&ui,"Enter",(Vector2){1174,648},36);
    }
    return ui.act;
}

void toy_reader_close(ToyReader *reader, ToyQuests *q, Game *game)
{
    if (reader->row) toy_interrupt(q);
    if (reader->held) game->pressed = false;
    *reader = (ToyReader){0};
}

bool toy_reader_update(ToyReader *reader, ToyQuests *q, const ToyWorld *w,
                       Game *game, const Art *art, ToyReadInput input)
{
    int row = toy_speak(q,w);
    if (!row) {
        toy_reader_close(reader,q,game);
        return false;
    }
    if (reader->row != row) {
        // Never spend the gesture which opened or restored this page.
        *reader = (ToyReader){.row=row};
        game->pressed = false;
        return true;
    }

    Action hit = toy_dialogue_panel(q,game,art,NULL,false);
    if (input.key == KEY_ESCAPE || input.key == KEY_ENTER || input.key == KEY_KP_ENTER) {
        reader->held = input.key == KEY_ESCAPE ? ACT_TALK_SKIP : ACT_TALK_NEXT;
        reader->ticket = toy_press(q,w);
    } else {
        if (input.press) {
            reader->held = hit.value == row ? hit.type : ACT_NONE;
            reader->ticket = toy_press(q,w);
            game->pressed = reader->held != ACT_NONE;
        }
        if (reader->held && (hit.type != reader->held || hit.value != row)) {
            reader->held = ACT_NONE;
            game->pressed = false;
        }
        if (!input.release) return true;
    }
    game->pressed = false;
    ActionType action = reader->held;
    reader->held = ACT_NONE;
    if (action != ACT_TALK_NEXT && action != ACT_TALK_SKIP) return true;
    if (!toy_ack(q,w,reader->ticket,row)) return true;
    if (action == ACT_TALK_SKIP) {
        // Only this exchange. In particular 659, 757 and 770 complete
        // different transactions, even if another group is already queued.
        const ToyGroup *group = toy_group(row);
        for (int next = row+1; next <= group->last; ++next)
            if (!toy_ack(q,w,toy_press(q,w),next)) break;
    }
    reader->row = q->reading;
    return true;
}
