#include "ui/widgets.h"
#include <stddef.h>

void construction_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    int lot = g->construction_lot;
    int price = day_skip_cost(d,lot);
    if (!price) return;
    int kind = lot_kinds[lot], left = d->construction[lot];
    bool helping = d->builder == lot+1, walking = d->builder == -(lot+1);
    bool assigned = helping || walking;
    bool queued = city_work_queued(NULL,d,&d->construction[lot]);
    bool free = !queued && ui_activity_available(g,PATRICK) && day_job(d,PATRICK).phase == WORK_IDLE;
    bool affordable = d->jelly >= price;
    ui_panel(ui,(Rectangle){256,120,768,480});
    if (ui->draw) {
        Font f = ui->art->title;
        ui_text(ui,f,queued ? "Waiting for a worker" : "Under construction",(Vector2){640,170},46,UI_HONEY);
        ui_image(ui,ui->art->objects[kind],(Rectangle){303,210,177,150},WHITE,true);
        const char *name = catalog[kind].name;
        ui_text(ui,f,name,(Vector2){735,230},ui_fit(f,name,38,434),UI_CREAM);
        Rectangle track = {521,264,428,24};
        DrawRectangleRounded(track,1,12,UI_SEA);
        DrawRectangleRoundedLinesEx(track,1,12,3,UI_HONEY);
        track.width *= 1.f-left/(float)build_ticks(lot);
        if (track.width > 0) DrawRectangleRounded(track,1,12,UI_KELP);
        const char *pace = queued ? "Starts automatically" : helping ? "Patrick building at 2x" : walking ? "Patrick on the way" :
                           g->fast ? "Town speed 20x" : "Town speed 1x";
        ui_text(ui,f,TextFormat("%s left   /   %s",ui_countdown(lot_eta(g,lot)),pace),(Vector2){735,319},27,UI_CREAM);
        DrawRectangleRounded((Rectangle){300,367,680,103},.29f,10,UI_SEA);
        DrawTexturePro(ui->art->builder,(Rectangle){0,0,384,416},
                       (Rectangle){297,365,96,104},(Vector2){0},0,WHITE);
        const char *status = assigned ? "Patrick is assigned here" : queued ? "Waiting for a free slot" :
                             free ? "Build twice as fast for free" :
                             !day_present(d,PATRICK) ? "Move Patrick in to get help" :
                             d->builder ? "Helping at another site" : d->visits[PATRICK] ? "Patrick is visiting home" :
                             day_trip(d,PATRICK) >= 0 ? "Patrick is on a fishing trip" :
                             season_busy(g,PATRICK) ? season_busy(g,PATRICK) : "Patrick is busy";
        ui_text(ui,f,status,(Vector2){544,400},ui_fit(f,status,25,288),UI_CREAM);
        ui_text(ui,f,"One site at a time",(Vector2){544,437},22,UI_AQUA);
        ui_image(ui,ui->art->ui[UI_JELLY],(Rectangle){702,387,54,63},WHITE,true);
        const char *wallet = TextFormat("%d jelly",d->jelly);
        ui_text(ui,f,wallet,(Vector2){855,399},ui_fit(f,wallet,29,181),UI_CREAM);
        const char *cost = affordable ? "1 per 30 sec at 1x" : TextFormat("Need %d more",price-d->jelly);
        ui_text(ui,f,cost,(Vector2){855,436},ui_fit(f,cost,22,187),affordable ? UI_HONEY : UI_CORAL);
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){296,494,154,66},"Wait",(Action){ACT_CLOSE,0},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){456,494,248,66},assigned ? "Call Patrick back" : "Send Patrick",
                  (Action){ACT_BUILDER,lot},assigned || free);
    ui_bar_button(ui,UI_GREEN,(Rectangle){710,494,274,66},TextFormat("Finish: %d jelly",price),
                  (Action){ACT_SKIP_BUILD,lot},affordable);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){991,144},74,NULL,(Action){ACT_CLOSE,0},true);
}
