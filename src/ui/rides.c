#include "ui/widgets.h"
#include "core/level.h"
#include "render/rides.h"

#include <stddef.h>

enum { COLUMNS = 5, ROWS = 4 };
_Static_assert(RESIDENT_COUNT-5 <= COLUMNS*ROWS, "Make room for another visitor");

static void caption(const Ui *ui, float x, float y, const char *text, float size, float width, Color color)
{
    if (!ui->draw) return;
    Font f = ui->art->title;
    ui_text(ui,f,text,(Vector2){x,y},ui_fit(f,text,size,width),color);
}

void ride_picture(const Ui *ui, RideKind kind, int facing, Rectangle dest)
{
    if (!ui->draw) return;
    const Ride ride = {.kind=kind,.facing=facing};
    draw_ride(ui->art,&ride,ride_fit(kind,facing,dest),false,WHITE);
}

static const char *refusal(const Game *g, RideKind kind, int who)
{
    if (!ride_carries(kind,who)) return "Too big";
    const char *reason = ui_resident_busy(g,who);
    return reason ? reason : ride_guest(&g->day,who) ? NULL : "Busy";
}

static void visitors(Ui *ui, const Ride *r)
{
    const Game *g = ui->game;
    int n = 0;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (!ride_carries(ROLLERCOASTER,who)) continue; // Takes everybody who may ride at all.
        const char *reason = refusal(g,r->kind,who);
        const bool chosen = who == g->ride_visitor;
        const Rectangle box = {548+113*(n%COLUMNS),181+72*(n/COLUMNS),107,66};
        ++n;
        const bool enabled = chosen || !reason, hover = enabled && ui_hover(ui,box);
        if (hover) ui->act = (Action){ACT_RIDE_VISITOR,who};
        if (!ui->draw) continue;
        const float x = box.x+box.width/2;
        DrawRectangleRounded(box,.3f,8,chosen ? (Color){24,114,94,255} : (Color){20,79,113,255});
        if (hover || chosen) DrawRectangleRoundedLinesEx(box,.3f,8,3,hover ? UI_HONEY : UI_KELP);
        if (reason) caption(ui,x,box.y+22,reason,19,97,UI_HONEY);
        else ui_image(ui,ui->art->people[who],(Rectangle){x-29,box.y+3,58,42},WHITE,false);
        if (chosen) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){box.x+79,box.y+5,23,23},WHITE,false);
        caption(ui,x,box.y+54,resident_names[who],19,99,enabled ? UI_CREAM : LIGHTGRAY);
    }
}

static void invite(Ui *ui, const Ride *r)
{
    const Game *g = ui->game;
    const int who = g->ride_visitor;
    const char *reason = who < 0 ? NULL : refusal(g,r->kind,who);
    caption(ui,828,162,"Choose a visitor",29,520,UI_CREAM);
    visitors(ui,r);
    const char *line = reason ? TextFormat("%s: %s",resident_names[who],reason) :
                       who >= 0 ? TextFormat("%s is ready to go!",resident_names[who]) :
                       r->kind == FERRIS_WHEEL ? TextFormat("Too big for a glove? Try the %s!",ride_name(ROLLERCOASTER)) :
                       "One visitor at a time.";
    caption(ui,828,491,line,23,540,reason ? UI_HONEY : UI_AQUA);
    ui_bar_button(ui,UI_GREEN,(Rectangle){643,515,370,66},"Start the ride",(Action){ACT_RIDE_START,who},
                  who >= 0 && !reason);
}

static void visit(Ui *ui, const Ride *r)
{
    const Game *g = ui->game;
    const char *name = resident_names[r->visitor];
    if (ui->draw) {
        DrawCircleV((Vector2){828,285},112,UI_AQUA);
        DrawCircleV((Vector2){828,285},106,UI_CREAM);
        ui_image(ui,ui->art->people[r->visitor],(Rectangle){748,203,160,164},WHITE,true);
    }
    const bool back = r->phase == RIDE_PAYS;
    caption(ui,828,430,TextFormat(back ? "%s is back!" : r->phase == RIDE_ABOARD ? "%s is aboard" : "%s is on the way",name),
            34,520,back ? UI_KELP : UI_CREAM);
    if (back) {
        const bool room = day_can_credit(&g->day,ride_pay);
        ui_bar_button(ui,UI_GREEN,(Rectangle){643,515,370,66},
                      room ? TextFormat("Collect %d coins + %d XP",ride_pay.coins,ride_pay.xp) : "Balance full",
                      (Action){ACT_RIDE_CLAIM,(int)r->kind},room);
    } else if (r->phase == RIDE_ABOARD) {
        caption(ui,828,481,TextFormat("Time left  %s",ui_countdown(ui_job_eta(g,r->ticks))),30,520,UI_AQUA);
        if (!ui->draw) return;
        Rectangle bar = {643,520,370,14};
        DrawRectangleRounded(bar,1,8,UI_INK);
        bar.width *= 1-r->ticks/(float)RIDE_TICKS;
        if (bar.width > 0) DrawRectangleRounded(bar,1,8,UI_KELP);
    } else caption(ui,828,481,"The ride starts at the doorstep.",26,520,UI_AQUA);
}

void ride_panel(Ui *ui)
{
    const Game *g = ui->game;
    const Ride *r = city_ride_kind(g->city,g->ride_kind);
    if (!r) return;
    const Rectangle panel = {119,84,1042,556};
    ui_block(ui,panel);
    ui_panel(ui,panel);
    ui_plank(ui,(Rectangle){395,47,490,79});
    caption(ui,640,84,ride_name(r->kind),42,445,UI_CREAM);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1135,103},77,NULL,(Action){ACT_CLOSE,0},true);
    if (ui->draw) {
        const Rectangle cards[] = {{161,138,358,462},{533,138,588,462}};
        for (int i = 0; i < 2; ++i) {
            DrawRectangleRounded(cards[i],.08f,10,UI_SEA);
            DrawRectangleRoundedLinesEx(cards[i],.08f,10,3,UI_BARK);
        }
        DrawRectangleRounded((Rectangle){180,157,320,274},.1f,10,(Color){184,231,236,255});
        ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){213,472,36,36},WHITE,true);
        ui_image(ui,ui->art->ui[UI_XP],(Rectangle){354,472,36,36},WHITE,true);
    }
    ride_picture(ui,r->kind,r->facing,(Rectangle){190,164,300,260});
    caption(ui,340,451,TextFormat("%s aboard at %dx",ui_countdown(ui_job_eta(g,RIDE_TICKS)),g->fast ? 20 : 1),
            24,330,UI_AQUA);
    caption(ui,290,490,TextFormat("+%d",ride_pay.coins),27,70,UI_HONEY);
    caption(ui,427,490,TextFormat("+%d",ride_pay.xp),27,70,UI_HONEY);
    ui_bar_button(ui,UI_BLUE,(Rectangle){195,519,290,62},ride_taken(r) ? "Move later" : "Move for free",
                  (Action){ACT_RIDE_MOVE,(int)r->kind},!ride_taken(r));
    if (r->phase == RIDE_OPEN) invite(ui,r);
    else visit(ui,r);
}
