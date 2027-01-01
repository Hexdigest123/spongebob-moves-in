/* The serving part of the October trial. A blocked street changes only
 * the pictures: the kitchen rules still choose who may receive a plate. */
#include "core/halloween.h"
#include "render/haunts.h"
#include "ui/widgets.h"

void haunt_button(Ui *ui)
{
    const Game *g = ui->game;
    if (g->drag_food >= 0 || !halloween_guest(&g->day,H_JENKINS_GUEST)) return;
    ui_bar_button(ui,UI_BLUE,(Rectangle){555,622-view_bounds().y,170,57},"Guests",
                  (Action){ACT_HAUNT_PANEL,-1},true);
}

static void card(Ui *ui, int kind, float x)
{
    static const char *const names[H_GUESTS] = {
        "Rusty Rickets","Ghost","Ghost","Ghost","Ghost","Ghost","Old Man Jenkins","Angler Fish","Slasher McGee"
    };
    const Game *g = ui->game;
    Rectangle box = {x-55,243,110,164};
    bool hot = ui_hover(ui,box);
    if (hot) ui->act = (Action){ACT_HAUNT_PANEL,kind};
    if (!ui->draw) return;
    bool selected = kind == g->haunt_guest;
    bool served = kind >= HAUNT_CASPER && kind <= HAUNT_GOOBER &&
                  (g->day.halloween.served & (1 << (kind-HAUNT_CASPER)));
    bool ready = halloween_dish(&g->day,kind) != NO_DISH;
    DrawRectangleRounded(box,.2f,10,hot ? (Color){24,95,119,255} : UI_SEA);
    DrawRectangleRoundedLinesEx(box,.2f,10,selected ? 5 : 2,selected ? UI_HONEY : ready ? UI_KELP : UI_BARK);
    Haunt h = g->haunts.guests[kind].pose;
    if (!haunt_count(g) || !h.opacity) h = (Haunt){.kind=kind};
    draw_haunt_card(ui->art,&h,(Vector2){x,354});
    Font title = ui->art->title;
    if (served) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x+17,246,36,36},WHITE,true);
    ui_text(ui,title,names[kind],(Vector2){x,385},ui_fit(title,names[kind],22,102),selected ? UI_HONEY : UI_CREAM);
}

void haunt_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    bool open = g->haunt_opened == d->season.opened && halloween_guest(d,H_JENKINS_GUEST);
    int count = 0;
    for (int i = 0; open && i < H_GUESTS; ++i) count += halloween_guest(d,i);
    float width = count < 6 ? 750 : 120*count+92;
    ui_panel(ui,(Rectangle){640-width/2,104,width,492});
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){640+width/2-22,129},82,NULL,(Action){ACT_CLOSE,0},true);
    if (!open) {
        ui_text(ui,ui->art->title,"The guests have left.",(Vector2){640,350},36,UI_CREAM);
        return;
    }
    if (ui->draw) {
        const SeasonGoal *goal = season_goal(d);
        Font title = ui->art->title;
        ui_text(ui,title,d->season.placed ? "Rusty's Rib Eye" : "A Strange Order",(Vector2){640,157},43,UI_CREAM);
        if (goal) {
            const char *label = goal->type == GOAL_EVENT && goal->amount > 1 ?
                                TextFormat("%s   %d / %d",goal->name,d->season.done,goal->amount) : goal->name;
            ui_text(ui,title,label,(Vector2){640,204},ui_fit(title,label,28,width-110),UI_HONEY);
        }
    }
    float x = 640-60*(count-1);
    for (int i = 0; i < H_GUESTS; ++i)
        if (halloween_guest(d,i)) {
            card(ui,i,x);
            x += 120;
        }
    int guest = g->haunt_guest;
    HauntDish dish = halloween_dish(d,guest);
    const char *label = dish == RYE_DISH ? halloween_menu[H_RYE].name : dish == PATTY_DISH ? recipes[BURGER].name :
                        dish == KEBOB_DISH ? halloween_menu[H_KEBOB].name : "No order ready for this guest";
    if (ui->draw) {
        bool picture = dish == RYE_DISH || dish == PATTY_DISH;
        if (picture) ui_image(ui,dish == RYE_DISH ? ui->art->ui[UI_RUSTY_ON_RYE] : ui->art->food[BURGER],
                              (Rectangle){493,421,74,63},WHITE,true);
        ui_text(ui,ui->art->title,label,(Vector2){picture ? 681 : 640,454},28,UI_CREAM);
    }
    ui_bar_button(ui,UI_GREEN,(Rectangle){518,490,244,70},"Serve",
                  (Action){ACT_HAUNT_SERVE,guest+H_GUESTS*(int)dish},dish != NO_DISH);
}
