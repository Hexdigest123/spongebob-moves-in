/* HEX-279, HEX-300: who wears what. Cards, clicks and number keys share wardrobe_card().
 * HEX-302: below the cards, the wish and the jobs that come with the outfit he's wearing. */
#include "ui/widgets.h"
#include "core/level.h"
#include "render/outfit_art.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { TAB_WIDTH = 216, TAB_GAP = 10, CARD_GAP = 14, CARD_TOP = 210, CARD_HEIGHT = 294, MARGIN = 40,
       STRIP_TOP = CARD_TOP+CARD_HEIGHT+10, STRIP_WIDTH = 900, WISH_ROW = 52, JOB_GAP = 6, STRIP_BOTTOM = 668 };
static const int closets[] = {SPONGEBOB,PATRICK,SQUIDWARD,KRABS};
enum { CLOSETS = sizeof closets/sizeof *closets };

// The size in the supplied atlas, data/atlas-data/portraits.json: many of the loose
// textures are squeezed to powers of two. An icon ends below the face, at this part
// of the height.
typedef struct { float width, height, face; } Figure;
static const Figure usual[RESIDENT_COUNT] = {
    [KRABS] = {165,232,.62f}, [SPONGEBOB] = {133,202,.6f}, [PATRICK] = {148,223,.48f}, [SQUIDWARD] = {80,224,.48f}
};
static const Figure dressed[OUTFIT_COUNT] = {
    [OUTFIT_ABRASIVE] = {142,208,.6f}, [OUTFIT_TUXEDO] = {68,217,.5f}, [OUTFIT_SANTA] = {176,254,.66f},
    [OUTFIT_SQUIDWARD_SANTA] = {76,230,.55f}, [OUTFIT_TREE] = {158,293,.6f}, [OUTFIT_SKELETON] = {121,154,.56f},
    [OUTFIT_MUMMY] = {138,190,.52f}, [OUTFIT_CUPID] = {199,209,.58f}, [OUTFIT_ANCHOR] = {194,218,.62f},
    [OUTFIT_MARTIAN] = {144,201,.5f}, [OUTFIT_NAVY] = {208,272,.62f}
};

static void picture(const Ui *ui, int who, int outfit, bool icon, Rectangle box, Color tint)
{
    if (!ui->draw) return;
    Texture2D t = outfit < 0 ? ui->art->people[who] : outfit_picture(ui->art,outfit);
    Figure f = outfit < 0 ? usual[who] : dressed[outfit];
    float part = icon ? f.face : 1;
    float k = fminf(box.width/f.width,box.height/(part*f.height)), w = k*f.width, h = k*part*f.height;
    DrawTexturePro(t,(Rectangle){0,0,t.width,part*t.height},
                   (Rectangle){box.x+(box.width-w)/2,box.y+box.height-h,w,h},(Vector2){0},0,tint);
}

void outfit_portrait(const Ui *ui, int who, int outfit, Rectangle box, Color tint)
{
    picture(ui,who,outfit,false,box,tint);
}

void outfit_icon(const Ui *ui, int who, int outfit, Rectangle box, Color tint)
{
    picture(ui,who,outfit,true,box,tint);
}

Action wardrobe_card(const Game *g, int index)
{
    int list[OUTFIT_COUNT], who = g->wardrobe;
    if (index < 0 || index > outfits_shown(&g->day,who,list)) return (Action){ACT_NONE,0};
    int outfit = index ? list[index-1] : -1;
    if (outfit >= 0 && !outfit_owned(&g->day,outfit))
        return outfit == OUTFIT_TUXEDO ? (Action){ACT_TUXEDO_PANEL,who} : (Action){ACT_BLOCK,0};
    return outfit_worn(&g->day,who) == outfit ? (Action){ACT_BLOCK,0} : (Action){ACT_WEAR,outfit};
}

Action wardrobe_tab(const Game *g, int step)
{
    int list[OUTFIT_COUNT], at = 0;
    while (at < CLOSETS && closets[at] != g->wardrobe) ++at;
    for (int i = 1; i < CLOSETS; ++i) {
        int who = closets[(at+CLOSETS+(step < 0 ? -i : i)) % CLOSETS];
        if (who != g->wardrobe && outfits_shown(&g->day,who,list)) return (Action){ACT_OUTFITS,who};
    }
    return (Action){ACT_BLOCK,0};
}

// Breaks at the space nearest to the middle.
void outfit_label(const Ui *ui, const char *text, Vector2 p, float size, float width, Color fill)
{
    Font f = ui->art->title;
    int length = (int)strlen(text), cut = 0;
    if (ui_measure(f,text,size).x > width)
        for (int i = 1; i < length; ++i)
            if (text[i] == ' ' && (!cut || abs(2*i-length) < abs(2*cut-length))) cut = i;
    if (!cut) {
        ui_text(ui,f,text,p,ui_fit(f,text,size,width),fill);
        return;
    }
    const char *lines[] = {TextSubtext(text,0,cut),text+cut+1};
    float fit = fminf(ui_fit(f,lines[0],size,width),ui_fit(f,lines[1],size,width));
    for (int i = 0; i < 2; ++i) ui_text(ui,f,lines[i],(Vector2){p.x,p.y+(i-.5f)*size},fit,fill);
}

static void condition(const Ui *ui, const char *text, bool met, Vector2 p, float width)
{
    Font f = ui->art->title;
    float size = ui_fit(f,text,19,width-(met ? 24 : 0)), x = p.x+(met ? 12 : 0);
    ui_text(ui,f,text,(Vector2){x,p.y},size,met ? UI_KELP : UI_HONEY);
    if (met) {
        float left = x-ui_measure(f,text,size).x/2-24;
        ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){left,p.y-11,21,21},WHITE,false);
    }
}

static void card(Ui *ui, int index, int outfit, Rectangle r)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    int who = g->wardrobe;
    bool owned = outfit < 0 || outfit_owned(d,outfit), worn = outfit_worn(d,who) == outfit;
    Action act = wardrobe_card(g,index);
    bool hover = ui_hover(ui,r);
    if (hover) ui->act = act;
    float x = r.x+r.width/2, width = r.width-20;
    if (ui->draw) {
        DrawRectangleRounded(r,.12f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(r,.12f,12,worn ? 5 : 3,hover && act.type != ACT_BLOCK ? WHITE :
                                    worn ? UI_KELP : UI_BARK);
        DrawEllipseV((Vector2){x,r.y+165},fminf(62,width/2),9,ColorAlpha(UI_AQUA,.3f));
        // Locked outfits stay dark, but you can see what you'd get.
        outfit_portrait(ui,who,outfit,(Rectangle){x-width/2,r.y+12,width,156},
                        owned ? WHITE : (Color){116,134,160,255});
        outfit_label(ui,outfit < 0 ? "Usual clothes" : outfit_defs[outfit].name,(Vector2){x,r.y+194},24,width,UI_CREAM);
        ui_key_chip(ui,TextFormat("%d",index+1),(Vector2){r.x+24,r.y+23},25);
    }
    Rectangle button = {r.x+12,r.y+240,r.width-24,46};
    if (owned && !worn) {
        ui_bar_button(ui,UI_GREEN,button,"Put on",act,true);
    } else if (outfit == OUTFIT_TUXEDO && !owned) {
        IndoorJob job = d->tuxedo;
        const char *label = job.phase == WORK_READY ? "Collect it" : job.phase == WORK_GOING ? "On his way" :
                            job.phase == WORK_INSIDE ? ui_countdown(ui_job_eta(g,job.ticks)) : "Look for it";
        ui_bar_button(ui,job.phase == WORK_READY ? UI_GREEN : UI_BLUE,button,label,act,true);
    }
    if (!ui->draw) return;
    Vector2 status = {x,button.y+button.height/2};
    if (worn) {
        ui_text(ui,ui->art->title,"Wearing",(Vector2){x+14,status.y},27,UI_KELP);
        ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x-73,status.y-16,32,32},WHITE,true);
    } else if (outfit == OUTFIT_ABRASIVE && !owned) {
        ui_text(ui,ui->art->title,"Locked",(Vector2){x,r.y+272},25,UI_PARCH);
        condition(ui,TextFormat("Reach level %d",ABRASIVE_LEVEL),
                  town_level(d->kitchen.xp).number >= ABRASIVE_LEVEL,(Vector2){x,r.y+227},width);
        condition(ui,"Build Squidward's House",day_built(d,SQUIDWARD_LOT),(Vector2){x,r.y+246},width);
    } else if (outfit == OUTFIT_TUXEDO && !owned) {
        condition(ui,"Have Squidward look for it",false,(Vector2){x,r.y+234},width);
    }
}

// His line, with what it takes to hear it: the wish only comes when a portion is left over.
static void wish_row(Ui *ui, const OutfitWish *wish, Rectangle r)
{
    if (!ui->draw) return;
    int stock = ui->game->day.kitchen.stock[wish->food];
    Font f = ui->art->title, body = ui->art->body;
    DrawRectangleRounded(r,.5f,12,UI_SEA);
    ui_image(ui,ui->art->food[wish->food],(Rectangle){r.x+14,r.y+2,r.height,r.height-4},WHITE,true);
    float x = r.x+(r.width+r.height)/2, width = r.width-r.height-48;
    const char *pay = TextFormat("+%d coins   +%d XP   + bonus   /   %s",wish->reward.coins,wish->reward.xp,
                                 stock ? TextFormat("%d in the Pantry",stock) : "Keep one ready in the Pantry");
    ui_text(ui,body,wish->line,(Vector2){x,r.y+15},ui_fit(body,wish->line,20,width),UI_CREAM);
    ui_text(ui,f,pay,(Vector2){x,r.y+37},19,stock ? UI_KELP : UI_HONEY);
}

static void job_row(Ui *ui, int index, Rectangle r)
{
    const Game *g = ui->game;
    const OutfitJobDef *def = &outfit_job_defs[index];
    IndoorJob job = g->day.outfit_jobs[index];
    int kind = def->place == JOB_KRUSTY_KRAB ? KRUSTY_KRAB : def->place < 0 ? -1 : lot_kinds[def->place];
    bool open = job.phase != WORK_IDLE || day_outfit_job_open(&g->day,index);
    bool hot = ui_hover(ui,r);
    if (hot) ui->act = open ? (Action){ACT_OUTFIT_JOB,index} : (Action){ACT_BLOCK,0};
    if (!ui->draw) return;
    hot = hot && open;
    DrawRectangleRounded(r,.5f,12,!open ? UI_BARK : hot ? (Color){24,129,150,255} : (Color){22,87,117,255});
    DrawRectangleRoundedLinesEx(r,.5f,12,hot ? 3 : 1,hot ? WHITE : open ? UI_AQUA : UI_TEAK);
    Rectangle icon = {r.x+12,r.y+3,r.height,r.height-6};
    if (kind < 0) outfit_icon(ui,outfit_defs[def->outfit].who,def->outfit,icon,WHITE);
    else ui_image(ui,ui->art->objects[kind],icon,open ? WHITE : (Color){150,150,150,230},true);
    const char *time = ui_countdown(ui_job_eta(g,job.ticks));
    const char *status = !open ? TextFormat("Build the %s first",catalog[kind].name) :
                         job.phase == WORK_READY ? "Collect reward" : job.phase == WORK_GOING ? "On the way" :
                         job.phase ? TextFormat("%s left",time) : job.ticks ? TextFormat("Cooldown %s",time) :
                         TextFormat("+%d coins   +%d XP   %d min",def->reward.coins,def->reward.xp,def->ticks/(60*SIM_HZ));
    Font f = ui->art->title;
    float x = r.x+(r.width+r.height)/2, width = r.width-r.height-54, line = r.height/4;
    ui_text(ui,f,def->name,(Vector2){x,r.y+line+1},ui_fit(f,def->name,fminf(21,.47f*r.height),width),
            hot ? WHITE : UI_CREAM);
    ui_text(ui,f,status,(Vector2){x,r.y+3*line},fminf(18,.4f*r.height),
            job.phase == WORK_READY ? UI_KELP : UI_HONEY);
    if (open) ui_text(ui,f,">",(Vector2){r.x+r.width-18,r.y+r.height/2},24,UI_HONEY);
}

// Two columns. More than four jobs share the same height.
static float extras(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    int who = ui->game->wardrobe, list[OUTFIT_JOB_COUNT], count = day_outfit_jobs(d,who,list);
    const OutfitWish *wish = outfit_wish(outfit_worn(d,who));
    float x = 640-STRIP_WIDTH/2, y = STRIP_TOP;
    if (wish) {
        wish_row(ui,wish,(Rectangle){x,y,STRIP_WIDTH,WISH_ROW});
        y += WISH_ROW+JOB_GAP;
    }
    int rows = (count+1)/2;
    float width = (STRIP_WIDTH-JOB_GAP)/2.f;
    float height = rows ? fminf(44,(STRIP_BOTTOM-y-(rows-1)*JOB_GAP)/rows) : 0;
    for (int i = 0; i < count; ++i) {
        bool alone = i == count-1 && i%2 == 0;
        Rectangle row = {alone ? 640-width/2 : x+i%2*(width+JOB_GAP),y+i/2*(height+JOB_GAP),width,height};
        job_row(ui,list[i],row);
    }
    return y+rows*(height+JOB_GAP)-JOB_GAP;
}

// The resident looks over the lower edge of the button, dressed as they are now.
static void tab(Ui *ui, int who, Rectangle r)
{
    bool selected = who == ui->game->wardrobe;
    ui_bar_button(ui,selected ? UI_GREEN : UI_BLUE,r,NULL,(Action){selected ? ACT_BLOCK : ACT_OUTFITS,who},true);
    if (!ui->draw) return;
    Font f = ui->art->title;
    const char *text = resident_names[who];
    float size = ui_fit(f,text,28,r.width-72), width = ui_measure(f,text,size).x;
    float x = r.x+(r.width-width-50)/2;
    outfit_icon(ui,who,outfit_worn(&ui->game->day,who),(Rectangle){x,r.y+7,44,r.height-15},WHITE);
    ui_text(ui,f,text,(Vector2){x+50+width/2,r.y+r.height*.48f},size,UI_CREAM);
}

void wardrobe_panel(Ui *ui)
{
    const Game *g = ui->game;
    int list[OUTFIT_COUNT], tabs = 0, most = 0, count = 1+outfits_shown(&g->day,g->wardrobe,list);
    for (int i = 0; i < CLOSETS; ++i) {
        int other[OUTFIT_COUNT], n = outfits_shown(&g->day,closets[i],other);
        tabs += n > 0;
        most = n+1 > most ? n+1 : most;
    }
    // Size the panel for the fullest closet, so it stays put when the tab changes.
    float step = fminf(250,(1160-CARD_GAP*(most-1.f))/most)+CARD_GAP;
    float cards = most*step-CARD_GAP, row = tabs*(TAB_WIDTH+TAB_GAP)-TAB_GAP;
    float width = fmaxf(STRIP_WIDTH,fmaxf(cards,row))+2*MARGIN;
    Ui measure = *ui;
    measure.draw = false;
    Rectangle panel = {640-width/2,82,width,extras(&measure)+34-82};
    ui_block(ui,panel);
    ui_panel(ui,panel);
    ui_plank(ui,(Rectangle){479,40,322,84});
    if (ui->draw) ui_text(ui,ui->art->title,"Outfits",(Vector2){640,80},45,UI_CREAM);

    float x = 640-row/2;
    for (int i = 0; i < CLOSETS; ++i) {
        int other[OUTFIT_COUNT];
        if (!outfits_shown(&g->day,closets[i],other)) continue;
        tab(ui,closets[i],(Rectangle){x,138,TAB_WIDTH,58});
        x += TAB_WIDTH+TAB_GAP;
    }
    if (tabs > 1) ui_key_chip(ui,"Tab",(Vector2){640-row/2-26,166},25);

    x = 640-(count*step-CARD_GAP)/2;
    for (int i = 0; i < count; ++i)
        card(ui,i,i ? list[i-1] : -1,(Rectangle){x+i*step,CARD_TOP,step-CARD_GAP,CARD_HEIGHT});
    extras(ui);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){panel.x+panel.width-24,94},78,NULL,(Action){ACT_CLOSE,0},true);
}
