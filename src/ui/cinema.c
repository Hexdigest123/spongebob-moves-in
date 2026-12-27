#include "ui/widgets.h"
#include "core/level.h"

#include <math.h>

static void caption(const Ui *ui, const char *text, int x, int y, int size, int width, Color color)
{
    Font f = ui->art->title;
    ui_text(ui,f,text,(Vector2){x,y},ui_fit(f,text,size,width),color);
}

static void marquee(const Ui *ui)
{
    Rectangle frame = {390,51,500,91};
    DrawRectangleRounded(frame,.45f,12,(Color){157,41,57,255});
    DrawRectangleRoundedLinesEx(frame,.45f,12,5,UI_BARK);
    DrawRectangleRoundedLinesEx((Rectangle){395,56,490,81},.4f,12,3,UI_HONEY);
    int step = ui->game->clock.ticks / 6 % 3;
    for (int i = 0; i < 21; ++i) {
        int x = 420+22*i;
        DrawCircle(x,66,4,(i+step)%3 ? UI_HONEY : WHITE);
        DrawCircle(x,127,4,(i+2*step)%3 ? UI_HONEY : WHITE);
    }
    caption(ui,"Reef Cinema",640,95,52,365,UI_CREAM);
}

static void stage(const Ui *ui)
{
    DrawRectangleRounded((Rectangle){176,159,425,443},.09f,12,(Color){48,34,72,255});
    DrawRectangleRoundedLinesEx((Rectangle){176,159,425,443},.09f,12,4,UI_BARK);
    // Two moving spotlights meet on the stage. The preview has its own pose
    // so a walk, a meal or a trip elsewhere never changes the performance.
    float swing = 15*sinf((ui->game->clock.ticks%180)*2*PI/180);
    for (int side = -1; side <= 1; side += 2) {
        Vector2 light = {389+side*141+swing,163};
        DrawTriangle(light,(Vector2){283,409},(Vector2){495,409},ColorAlpha(UI_HONEY,.12f));
        for (int i = 0; i < 4; ++i) {
            float x = 389+side*(192-i*20);
            DrawEllipseV((Vector2){x,233-i*15},19,71-15*i,(Color){131,28,63,255});
            DrawEllipseV((Vector2){x,226-i*15},15,64-15*i,(Color){198,49,71,255});
        }
    }
    DrawEllipseV((Vector2){389,409},106,13,(Color){158,103,103,255});
    DrawEllipseV((Vector2){389,407},79,10,(Color){240,178,110,255});
    if (ui->art->cast) draw_actor(ui->art,PREVIEW_JOB,(Rectangle){290,220,198,189},false,WHITE);
    else ui_image(ui,ui->art->people[GENE],(Rectangle){290,220,198,189},WHITE,true);
    caption(ui,resident_names[GENE],389,192,37,258,UI_HONEY);
}

static void critic(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    if (ui->draw) stage(ui);
    if (!day_present(d,GENE)) {
        if (ui->draw) {
            caption(ui,"\"I give this place two fins up!\"",389,450,27,394,UI_CREAM);
            caption(ui,"Invite the film critic to live at the Reef.",389,488,23,392,UI_AQUA);
        }
        bool room = day_can_credit(d,(Payout){0,10,0});
        ui_bar_button(ui,UI_GREEN,(Rectangle){209,518,360,68},room ? "Welcome the critic   +10 XP" : "Balance full",
                      (Action){ACT_WELCOME_GENE,0},room);
        return;
    }
    IndoorJob job = day_job(d,GENE);
    bool inspecting = d->critic.phase != CRITIC_HOME;
    int rent = day_rent_left(d,GENE);
    if (ui->draw) {
        const char *headline = inspecting ? job.phase == WORK_READY ? "The verdict is ready!" :
                               job.phase == WORK_INSIDE ? TextFormat("Inside the Krusty Krab   %s left",
                                   ui_countdown(ui_job_eta(g,job.ticks))) : "Inspecting the Krusty Krab" :
                               job.phase == WORK_GOING ? "Walking to the Reef" :
                               job.phase == WORK_READY ? "The new review is ready!" :
                               job.phase == WORK_INSIDE ? TextFormat("Writing a review   %s left",
                                   ui_countdown(ui_job_eta(g,job.ticks))) :
                               gene_review(d->work_done[GENE]);
        caption(ui,headline,389,450,26,391,UI_CREAM);
        const char *payment = rent ? TextFormat("Rent in %s at %dx",ui_countdown(ui_job_eta(g,rent)),g->fast ? 20 : 1)
                                   : "Rent ready!   60 coins + 5 XP";
        caption(ui,payment,389,488,23,387,UI_AQUA);
    }
    Rectangle button = {185,519,165,65};
    if (!rent) {
        bool room = day_can_credit(d,(Payout){60,5,0});
        ui_bar_button(ui,UI_GREEN,button,room ? "Collect rent" : "Balance full",(Action){ACT_RENT,CINEMA_LOT},room);
    } else {
        bool find = resident_available(g,GENE) || lagoon_busy(d,GENE);
        ui_bar_button(ui,UI_BLUE,button,find ? "Find critic" : critic_busy(d,GENE) ? "Away" : "Inside",
                      (Action){ACT_RESIDENT,GENE},find);
    }
    ui_bar_button(ui,UI_GREEN,(Rectangle){352,519,240,65},
                  inspecting ? "Check inspection" : job.phase == WORK_READY ? "Review ready!" : work_name(GENE),
                  (Action){inspecting ? ACT_CRITIC_PANEL : ACT_WORK_PANEL,GENE},true);
}

static const char *showtime(const Game *g, bool pair)
{
    const FirstDay *d = &g->day;
    const Outing *o = &d->outing;
    if (pair && !day_present(d,PATRICK)) return "Welcome Patrick to join in.";
    if (pair && o->kind == MARS_TRIP) return o->ticks ? "On a trip to Mars" : "Mars reward ready!";
    if (!pair && !d->movie && d->work[DAVE].phase)
        return d->work[DAVE].phase == WORK_READY ? "Claim Dave's sightseeing reward" : "Dave is sightseeing";
    if (pair ? o->kind == MOVIE_NIGHT : d->movie) {
        if (pair ? o->inside != OUTING_PAIR && o->ticks : d->work[DAVE].phase == WORK_GOING)
            return "Walking to the Reef";
        int ticks = pair ? o->ticks : d->work[DAVE].ticks;
        return ticks ? TextFormat("Showing now   %s left",ui_countdown(ui_job_eta(g,ticks))) : "Reward ready!";
    }
    int wait = pair ? o->cooldown[MOVIE_NIGHT-1] : d->movie_cooldown;
    if (wait) return TextFormat("Next show in %s",ui_countdown(ui_job_eta(g,wait)));
    if (pair && (!ui_activity_available(g,SPONGEBOB) || !ui_activity_available(g,PATRICK) ||
                 day_job(d,SPONGEBOB).phase || day_job(d,PATRICK).phase)) return "Waiting for both friends";
    if (!pair && !ui_activity_available(g,DAVE)) return "Dave is busy";
    return TextFormat("%s at %dx",ui_countdown(ui_job_eta(g,MOVIE_TICKS)),g->fast ? 20 : 1);
}

static void ticket(Ui *ui, bool pair, int y)
{
    bool unlocked = !pair || day_present(&ui->game->day,PATRICK);
    if (ui->draw) {
        Rectangle stub = {622,y,480,211};
        DrawRectangleRounded(stub,.16f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(stub,.16f,12,4,UI_BARK);
        Color edge = pair ? UI_HONEY : UI_AQUA;
        for (int i = 0; i < 12; ++i) DrawRectangle(756,y+15+16*i,3,8,ColorAlpha(edge,.55f));
        DrawCircle(689,y+105,58,edge);
        DrawCircle(689,y+105,54,(Color){31,98,130,255});
        if (pair) outing_portraits(ui,(Vector2){689,y+105},94,WHITE);
        else ui_image(ui,ui->art->people[DAVE],(Rectangle){643,y+57,92,96},WHITE,true);
        caption(ui,pair ? "Movie night" : "Popcorn outing",929,y+35,35,310,edge);
        caption(ui,pair ? "SpongeBob & Patrick" : "Dave",929,y+77,28,306,UI_CREAM);
        caption(ui,showtime(ui->game,pair),929,y+112,23,306,UI_CREAM);
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){775,y+135,308,62},
                  pair ? "Movie night for two" : "Dave's outing",
                  pair ? (Action){ACT_OUTING_PANEL,0} : (Action){ACT_MOVIE_PANEL,DAVE},unlocked);
}

void cinema_panel(Ui *ui)
{
    ui_panel(ui,(Rectangle){130,94,1020,555});
    if (ui->draw) marquee(ui);
    critic(ui);
    ticket(ui,false,159);
    ticket(ui,true,391);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1122,117},82,NULL,(Action){ACT_CLOSE,0},true);
}
