#include "ui/widgets.h"
#include "core/level.h"

static void label(const Ui *ui, const char *text, int x, int y, int width, int size, Color color)
{
    Font f = ui->art->title;
    ui_text(ui,f,text,(Vector2){x,y},ui_fit(f,text,size,width),color);
}

static void portrait(const Ui *ui)
{
    Rectangle frame = {207,157,329,328};
    DrawRectangleRounded(frame,.08f,12,(Color){182,218,231,255});
    DrawRectangleRoundedLinesEx(frame,.08f,12,4,UI_BARK);
    for (int i = 0; i < 15; ++i) {
        int y = 174+18*i;
        if (!(i%3)) DrawRectangle(214,y,315,3,(Color){102,142,163,255});
        else {
            DrawRectangle(214,y,19,2,UI_SEA);
            DrawRectangle(510,y,19,2,UI_SEA);
        }
    }
    DrawEllipseV((Vector2){371,434},105,12,ColorAlpha(UI_SEA,.28f));
    Rectangle box = {243,177,256,256};
    if (ui->art->cast) draw_actor(ui->art,PREVIEW_JOB,box,false,WHITE);
    else ui_image(ui,ui->art->people[MAN_RAY],box,WHITE,true);
    ui_plank(ui,(Rectangle){247,422,248,69});
    label(ui,"Man Ray",371,454,194,41,UI_CREAM);
}

static void entry(const Ui *ui, int y, bool done, Texture2D icon, const char *name, const char *detail)
{
    if (!ui->draw) return;
    Vector2 badge = {623,y+47};
    DrawCircleV(badge,40,done ? UI_KELP : UI_HONEY);
    DrawCircleV(badge,36,UI_PARCH);
    ui_image(ui,icon,(Rectangle){594,y+18,58,58},WHITE,true);
    if (done) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){629,y+48,42,42},WHITE,true);
    label(ui,name,852,y+27,353,32,done ? UI_KELP : UI_CREAM);
    label(ui,detail,852,y+65,352,25,UI_AQUA);
}

static void meal(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    Wish wish = d->wishes[MAN_RAY];
    bool served = wish.served > 0;
    bool find = resident_available(g,MAN_RAY) || lagoon_busy(d,MAN_RAY);
    bool cook = !served && !d->kitchen.stock[wish.food];
    const char *hint = served ? "First meal served!" :
                       cook ? TextFormat("Make %s",recipes[wish.food].name) :
                       find ? TextFormat("Drag %s to his wish.",recipes[wish.food].name) :
                       "Serve him when he steps out.";
    entry(ui,221,served,ui->art->food[served ? BURGER : wish.food],"Serve a meal",hint);
    const char *action = cook ? TextFormat("Find %s",catalog[recipe_source(wish.food)].name) :
                         find ? "Find Man Ray" : "Inside the Jail";
    ui_bar_button(ui,UI_BLUE,(Rectangle){678,313,349,58},action,
                  cook ? (Action){ACT_FIND,recipe_source(wish.food)} : (Action){ACT_RESIDENT,MAN_RAY},cook || find);
}

static void visit(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    IndoorJob job = d->work[MAN_RAY];
    bool ready = job.phase == WORK_READY;
    int wait = day_work_cooldown(d,MAN_RAY,false);
    Payout reward = work_reward(MAN_RAY);
    const char *detail = ready ? "Your reward is ready!" :
                         job.phase == WORK_GOING ? "Walking to the Jail" :
                         job.phase == WORK_INSIDE ? TextFormat("%s left at %dx",
                            ui_countdown(ui_job_eta(g,job.ticks)),g->fast ? 20 : 1) :
                         wait ? TextFormat("Next visit in %s",ui_countdown(ui_job_eta(g,wait))) :
                         TextFormat("%d coins and %d XP",reward.coins,reward.xp);
    entry(ui,387,d->work_done[MAN_RAY] > 0,ui->art->objects[JAIL],work_name(MAN_RAY),detail);
    ui_bar_button(ui,UI_GREEN,(Rectangle){678,480,349,58},ready ? "View reward" :
                  job.phase ? "Check visit" : "Plan visit",(Action){ACT_WORK_PANEL,MAN_RAY},true);
}

void jail_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    int rent = day_rent_left(d,MAN_RAY);
    int finished = (d->wishes[MAN_RAY].served > 0) + (d->work_done[MAN_RAY] > 0);
    if (ui->draw) {
        ui_panel(ui,(Rectangle){161,103,958,532});
        ui_plank(ui,(Rectangle){389,56,502,86});
        label(ui,"Visiting hours",640,97,420,48,UI_CREAM);
        portrait(ui);
        label(ui,rent ? TextFormat("Rent in %s at %dx",ui_countdown(ui_job_eta(g,rent)),g->fast ? 20 : 1)
                      : "Rent ready!",371,514,319,25,UI_CREAM);
        Rectangle list = {559,157,511,403};
        DrawRectangleRounded(list,.08f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(list,.08f,12,4,UI_BARK);
        label(ui,finished == 2 ? "First visit complete!" : TextFormat("First visit   %d / 2",finished),
              815,190,450,35,finished == 2 ? UI_KELP : UI_HONEY);
        DrawRectangle(587,216,455,2,ColorAlpha(UI_AQUA,.35f));
        DrawRectangle(587,379,455,2,ColorAlpha(UI_AQUA,.35f));
        label(ui,finished == 2 ? "\"I was only visiting. Honest!\"" : "\"First lunch. THEN we plot!\"",
              815,586,495,26,UI_CREAM);
    }
    bool room = day_can_credit(d,(Payout){120,10,0});
    ui_bar_button(ui,UI_GREEN,(Rectangle){206,536,331,62},
                  rent ? "120 coins + 10 XP" : room ? "Collect rent" : "Balance full",
                  (Action){ACT_RENT,JAIL_LOT},!rent && room);
    meal(ui);
    visit(ui);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1092,124},82,NULL,(Action){ACT_CLOSE,0},true);
}
