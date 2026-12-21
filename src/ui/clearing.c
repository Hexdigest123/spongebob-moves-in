/* A small confirmation beside the selected plant, with the exact terms of
 * the transaction. Until Clear is pressed, the piece stays in the town. */
#include "ui/widgets.h"
#include "core/city_clear.h"
#include "render/scenery.h"

#include <math.h>
#include <stdio.h>

static void label(Ui *ui, const char *text, Vector2 center, float width, Color color)
{
    if (!ui->draw) return;
    Font font = ui->art->body;
    float size = ui_fit(font,text,24,width);
    Vector2 m = ui_measure(font,text,size);
    DrawTextEx(font,text,(Vector2){center.x-m.x/2,center.y-m.y/2},size,.02f*size,color);
}

void clearing_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    SceneryHit hit;
    ui->act = (Action){ACT_CLOSE,0}; // A click outside cancels.
    if (!scenery_piece(g,ui->art,g->clear_cell,g->clear_part,&hit) ||
        hit.kind != g->clear_kind || !day_expansions(d) || day_clearing(d,hit.cell,hit.part) >= 0) return;
    ClearOffer offer = day_clear_offer(d,hit.kind);
    bool first = !day_has_cleared(d);
    bool space = first;
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) space |= !d->clearing[i].kind;
    int slots = city_work_slots(g->city,d);
    bool busy = offer.seconds && !slots;
    int missing = offer.cost - d->kitchen.coins;
    bool enabled = offer.cost && space && !busy && missing <= 0;
    bool cake = day_cake_unlocked(d) && cake_center_in_range(hit.cell) &&
                (city_cake_parts(g->city,d,&g->town,hit.cell) & (1 << hit.part));

    // Keep the piece and the HUD visible. Switch sides near the right edge.
    Rectangle view = view_bounds();
    Rectangle b = hit.box;
    float x = b.x + b.width/2 > VIEW_W/2 ? b.x-434 : b.x+b.width+26;
    x = fminf(VIEW_W-view.x-418,fmaxf(view.x+10,x));
    float height = cake ? 296 : 220;
    float y = fminf(558-view.y-height,fmaxf(view.y+132,b.y+b.height/2-height/2));
    Rectangle r = {x,y,408,height};
    ui_block(ui,r);
    ui_panel(ui,r);
    if (ui->draw) {
        Rectangle well = {x+17,y+44,374,95};
        DrawRectangleRounded(well,.24f,10,UI_PARCH);
        DrawRectangleRoundedLinesEx(well,.24f,10,2,UI_TEAK);
        ui_image(ui,ui->art->objects[hit.kind],(Rectangle){x+27,y+56,73,71},WHITE,true);
        ui_plank(ui,(Rectangle){x+67,y-19,274,65});
        const char *name = catalog[hit.kind].name;
        ui_text(ui,ui->art->title,name,(Vector2){x+204,y+12},ui_fit(ui->art->title,name,32,237),UI_CREAM);
        int s = offer.seconds;
        const char *time = !s ? "Instant" : s >= 3600 && !(s%3600) ? TextFormat("%d hr",s/3600) :
                           s >= 60 ? TextFormat("%d min",s/60) : TextFormat("%d sec",s);
        ui_image(ui,ui->art->ui[UI_TIMER],(Rectangle){x+108,y+51,36,36},WHITE,true);
        label(ui,time,(Vector2){x+193,y+69},90,UI_BARK);
        ui_image(ui,ui->art->ui[UI_XP],(Rectangle){x+246,y+48,42,42},WHITE,true);
        label(ui,TextFormat("+%d XP",offer.xp),(Vector2){x+333,y+69},90,UI_BARK);
        const char *detail = first ? "First clear: +25 coins, +25 XP" :
            busy ? "Wait for a build or clear to finish." :
            !space ? "Collect a clearing star first." :
            offer.jelly_max == 10 ? "Chance of 2-10 jelly" :
            offer.jelly_max > 1 ? TextFormat("Chance of 1-%d jelly",offer.jelly_max) :
            offer.jelly_max ? "Chance of 1 jelly" : "Collect the star when ready.";
        label(ui,detail,(Vector2){x+243,y+(first ? 98 : 112)},278,UI_SEA);
        if (first) label(ui,"Plus 1 or 2 jelly!",(Vector2){x+243,y+121},266,UI_BARK);
    }
    char text[48];
    if (busy) snprintf(text,sizeof text,"2 / 2 jobs busy");
    else if (!space) snprintf(text,sizeof text,"Collect a star");
    else if (missing > 0) snprintf(text,sizeof text,"Need %d more coins",missing);
    else snprintf(text,sizeof text,"Clear for %d coins",offer.cost);
    ui_bar_button(ui,UI_BLUE,(Rectangle){x+15,y+148,127,58},"Cancel",(Action){ACT_CLOSE,0},true);
    ui_bar_button(ui,UI_GREEN,(Rectangle){x+149,y+148,245,58},text,(Action){ACT_CLEAR,0},enabled);
    if (cake) {
        ui_bar_button(ui,UI_PLANK,(Rectangle){x+20,y+216,368,62},NULL,(Action){ACT_CAKE_PREVIEW,0},true);
        if (ui->draw) {
            cake_icon(ui,(Vector2){x+59,y+248},52);
            ui_text(ui,ui->art->title,"Exploding cake",(Vector2){x+222,y+236},27,UI_CREAM);
            ui_text(ui,ui->art->title,TextFormat("Preview 5 × 5  /  %d jelly",CAKE_JELLY_PRICE),
                    (Vector2){x+222,y+261},19,UI_HONEY);
        }
    }
}
