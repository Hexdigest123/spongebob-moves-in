#include "ui/widgets.h"
#include "core/level.h"

#include <stddef.h>

static void caption(const Ui *ui, const char *text, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui->art->title;
    ui_text(ui,f,text,(Vector2){x,y},ui_fit(f,text,size,width),ink);
}

static void speech(const Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    const char *line = d->lab_ticks < 0 ? "It works! Quick, collect it before he improves it." :
                       d->lab_ticks > 0 ? "Plankton, the red wire isn't a jump rope." :
                       d->robot_parts >= PARTS_LIMIT ? "One more part and I'll need a bigger hard drive." :
                       d->lab_done ? "Another robot? Fine. This one does the dishes." :
                       "He asked for an army. Let's start with one.";
    // Restore the dialogue atlas proportions of Karen's packed portrait.
    Texture2D karen = ui->art->ui[UI_KAREN];
    DrawTexturePro(karen,(Rectangle){0,0,karen.width,karen.height},
                   (Rectangle){245,132,174,106},(Vector2){0},0,WHITE);
    Rectangle bubble = {450,136,573,98};
    DrawRectangleRounded(bubble,.38f,10,UI_CREAM);
    DrawTriangle((Vector2){452,172},(Vector2){428,194},(Vector2){452,200},UI_CREAM);
    Font f = ui->art->title;
    DrawTextEx(f,"Karen",(Vector2){474,148},27,.5f,UI_TEAK);
    float size = ui_fit(ui->art->body,line,26,525);
    DrawTextEx(ui->art->body,line,(Vector2){474,198-size/2},size,size*.02f,UI_SEA);
}

static void gear(Vector2 p, float radius, float angle)
{
    for (int i = 0; i < 4; ++i)
        DrawRectanglePro((Rectangle){p.x,p.y,radius*.45f,radius*2},
                         (Vector2){radius*.225f,radius},angle+45*i,UI_HONEY);
    DrawRing(p,radius*.31f,radius*.78f,0,360,32,UI_HONEY);
    DrawCircleV(p,radius*.31f,UI_SEA);
}

static void robot(const Ui *ui)
{
    DrawEllipseV((Vector2){465,487},105,15,ColorAlpha(UI_AQUA,.22f));
    DrawEllipseV((Vector2){465,487},65,9,ColorAlpha(BLACK,.38f));
    draw_actor(ui->art,PREVIEW_JOB,(Rectangle){406,389,100,100},true,WHITE);
    Texture2D plankton = ui->art->people[PLANKTON];
    DrawTexturePro(plankton,(Rectangle){0,0,plankton.width,plankton.height},
                   (Rectangle){273,350,73,146},(Vector2){0},0,WHITE);
}

static const char *blocked(const Game *g)
{
    const FirstDay *d = &g->day;
    if (!day_built(d,CHUM_LOT)) return "Open the Chum Bucket";
    if (d->robot_parts >= PARTS_LIMIT) return "Parts full - sell one";
    if (d->work[PLANKTON].phase == WORK_READY) return "Claim the drum reward";
    if (d->work[PLANKTON].phase != WORK_IDLE) return "Plankton is drumming";
    if (g->meals[PLANKTON].left) return "Plankton is eating";
    if (g->celebration_left[PLANKTON]) return "Plankton is celebrating";
    if (!ui_activity_available(g,PLANKTON)) return "Plankton is busy";
    return NULL;
}

static void experiment(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    bool ready = d->lab_ticks < 0, running = d->lab_ticks > 0;
    int speed = g->fast ? 20 : 1;
    int ticks = running ? d->lab_ticks : LAB_TICKS;
    const char *time = ui_countdown((ticks+speed-1)/speed);
    caption(ui,"Mini robot experiment",820,299,384,35,UI_CREAM);
    caption(ui,ready ? "Experiment complete!" :
            TextFormat("%s %s  at %dx",running ? "Time left:" : "Build time:",time,speed),
            820,343,376,25,ready ? UI_KELP : UI_AQUA);
    caption(ui,TextFormat("+%d coins     +%d XP     +1 part",lab_reward.coins,lab_reward.xp),
            820,385,378,26,UI_HONEY);
    Rectangle button = {638,420,364,71};
    if (running) {
        if (!ui->draw) return;
        Rectangle bar = {653,429,334,14};
        DrawRectangleRounded(bar,1,8,UI_INK);
        bar.width *= 1-d->lab_ticks/(float)LAB_TICKS;
        if (bar.width > 0) DrawRectangleRounded(bar,1,8,UI_KELP);
        caption(ui,"Plankton's in the lab. Drums off!",820,475,375,23,UI_CREAM);
    } else if (ready) {
        bool room = day_can_credit(d,lab_reward);
        ui_bar_button(ui,UI_GREEN,button,room ? "Claim experiment" : "Balance full",
                      (Action){ACT_LAB_CLAIM,0},room);
    } else {
        const char *reason = blocked(g);
        ui_activity_button(ui,UI_GREEN,button,reason ? reason : "Start with Plankton",
                           (Action){ACT_LAB_START,0},!reason,(d->lab_cooldown+speed-1)/speed);
    }
}

void lab_panel(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    Rectangle panel = {189,78,902,581};
    ui_block(ui,panel);
    ui_panel(ui,panel);
    ui_plank(ui,(Rectangle){446,44,388,78});
    caption(ui,"Karen's lab",640,81,335,45,UI_CREAM);
    if (ui->draw) {
        speech(ui);
        Rectangle stage = {235,257,810,266};
        DrawRectangleRounded(stage,.15f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(stage,.15f,12,4,UI_BARK);
        DrawLineEx((Vector2){602,281},(Vector2){602,499},2,ColorAlpha(UI_AQUA,.36f));
        robot(ui);
        DrawRectangleRounded((Rectangle){613,543,432,78},.45f,10,UI_SEA);
        gear((Vector2){659,582},26,12);
        caption(ui,TextFormat("Robot parts   %d / %d",d->robot_parts,PARTS_LIMIT),854,565,318,27,UI_HONEY);
        caption(ui,TextFormat("Experiments claimed: %d",d->lab_done),854,599,318,22,UI_CREAM);
    }
    experiment(ui);
    // Keep sales clear of both lab entry buttons and the experiment reward.
    bool room = day_can_credit(d,(Payout){10,0,0});
    ui_bar_button(ui,UI_BLUE,(Rectangle){235,549,345,67},
                  room ? "Sell 1 part: 10 coins" : "Balance full",
                  (Action){ACT_LAB_SELL,0},room && d->robot_parts > 0);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1062,99},76,NULL,(Action){ACT_CLOSE,0},true);
}

static void robot_card(Ui *ui, int who, float x)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    IndoorJob job = d->work[who];
    bool ready = job.phase == WORK_READY;
    if (ui->draw) {
        Rectangle card = {x-136,201,272,298};
        Color trim = who == BOT_RED ? UI_CORAL : who == BOT_GREEN ? UI_KELP : UI_AQUA;
        DrawRectangleRounded(card,.17f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(card,.17f,12,3,trim);
        DrawCircleV((Vector2){x,285},66,trim);
        DrawCircleV((Vector2){x,285},62,UI_CREAM);
        ui_image(ui,activity_portrait(g,ui->art,who),(Rectangle){x-55,230,110,110},WHITE,true);
        caption(ui,resident_names[who],x,374,244,30,UI_CREAM);
        int cooldown = day_work_cooldown(d,who,false);
        int speed = g->fast ? 20 : 1;
        const char *status = ready ? "Reward ready!" :
            job.phase != WORK_IDLE ? TextFormat("Time left: %s",ui_countdown((job.ticks+speed-1)/speed)) :
            cooldown ? TextFormat("Cooldown: %s",ui_countdown((cooldown+speed-1)/speed)) :
            d->visits[who] ? "Visiting home" :
            g->meals[who].left ? "Eating" : !ui_activity_available(g,who) ? "Busy" : "Ready to work";
        caption(ui,status,x,409,244,24,ready ? UI_KELP : UI_HONEY);
    }
    ui_bar_button(ui,ready ? UI_GREEN : UI_BLUE,(Rectangle){x-121,428,242,58},
                  work_name(who),(Action){ACT_WORK_PANEL,who},day_work_unlocked(d,who));
}

void workshop_panel(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    int rent = day_rent_left(d,day_tenant(WORKSHOP_LOT));
    ui_panel(ui,(Rectangle){154,100,972,542});
    ui_plank(ui,(Rectangle){357,67,566,78});
    caption(ui,catalog[WORKSHOP].name,640,104,500,43,UI_CREAM);
    caption(ui,"Meet the Toasterbots! Choose an activity for each one.",640,168,850,28,UI_CREAM);
    for (int who = BOT_RED; who <= BOT_BLUE; ++who)
        robot_card(ui,who,640+298*(who-BOT_GREEN));
    if (ui->draw) {
        DrawRectangleRounded((Rectangle){206,520,868,88},.38f,10,UI_SEA);
        ui_image(ui,ui->art->objects[WORKSHOP],(Rectangle){227,525,80,78},WHITE,true);
        caption(ui,"Shared rent every 6 hours",535,545,420,26,UI_CREAM);
        caption(ui,"+100 coins     +18 XP",535,581,420,25,UI_HONEY);
    }
    bool room = day_can_credit(d,(Payout){100,18,0});
    int speed = ui->game->fast ? 20 : 1;
    const char *label = rent ? TextFormat("Rent in %s at %dx",ui_countdown((rent+speed-1)/speed),speed) :
                        room ? "Collect rent" : "Balance full";
    ui_bar_button(ui,UI_GREEN,(Rectangle){761,532,296,64},label,
                  (Action){ACT_RENT,WORKSHOP_LOT},!rent && room);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1103,116},80,NULL,(Action){ACT_CLOSE,0},true);
}

static void officer_card(Ui *ui, int who, float x)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    IndoorJob job = d->work[who];
    bool ready = job.phase == WORK_READY;
    int speed = g->fast ? 20 : 1;
    if (ui->draw) {
        bool tall = who == OFFICER_TALL;
        Color trim = tall ? UI_AQUA : UI_CORAL;
        Rectangle card = {x-217,191,434,286};
        DrawRectangleRounded(card,.16f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(card,.16f,12,3,trim);
        DrawCircleV((Vector2){x-138,271},62,UI_CREAM);
        Rectangle body = {x-188,tall ? 217 : 237,100,tall ? 108 : 88};
        if (ui->art->cast) draw_actor(ui->art,who,body,false,WHITE);
        else ui_image(ui,ui->art->people[who],body,WHITE,true);
        caption(ui,resident_names[who],x+62,224,266,34,trim);
        int cooldown = day_work_cooldown(d,who,false);
        const char *status = ready ? "Job reward ready!" :
            job.phase == WORK_GOING ? "Walking to the station" :
            job.phase == WORK_INSIDE ? TextFormat("On duty: %s",ui_countdown((job.ticks+speed-1)/speed)) :
            cooldown ? TextFormat("Cooldown: %s",ui_countdown((cooldown+speed-1)/speed)) :
            g->meals[who].left ? "Eating" : d->visits[who] ? "Visiting the station" :
            ui_activity_available(g,who) ? "Ready to work" : "Busy";
        caption(ui,status,x+62,265,260,25,ready ? UI_KELP : UI_HONEY);
        Wish wish = d->wishes[who];
        if (wish.served) {
            caption(ui,"First meal served!",x+62,306,260,24,UI_KELP);
        } else {
            ui_image(ui,ui->art->food[wish.food],(Rectangle){x-61,285,42,42},WHITE,true);
            caption(ui,TextFormat("Serve %s",recipes[wish.food].name),x+84,306,202,24,UI_CREAM);
        }
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){x-196,343,115,58},"Find",
                  (Action){ACT_RESIDENT,who},resident_available(g,who) && !g->meals[who].left);
    ui_bar_button(ui,ready ? UI_GREEN : UI_BLUE,(Rectangle){x-73,343,269,58},
                  ready ? "View job reward" : work_name(who),(Action){ACT_WORK_PANEL,who},day_work_unlocked(d,who));
    int rent = day_rent_left(d,who);
    if (rent > 0) {
        caption(ui,TextFormat("Rent in %s at %dx",ui_countdown((rent+speed-1)/speed),speed),
                x,435,375,26,UI_CREAM);
        return;
    }
    bool room = day_can_credit(d,(Payout){25,2,0});
    ui_bar_button(ui,UI_GREEN,(Rectangle){x-196,407,392,56},room ? "Collect rent" : "Balance full",
                  (Action){ACT_POLICE_RENT,who},room);
}

void police_panel(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    ui_panel(ui,(Rectangle){144,98,992,556});
    ui_plank(ui,(Rectangle){377,65,526,78});
    caption(ui,catalog[POLICE_STATION].name,640,102,490,44,UI_CREAM);
    caption(ui,"Each officer pays 25 coins and 2 XP in rent every 6 hours.",640,164,865,27,UI_CREAM);
    officer_card(ui,OFFICER_TALL,411);
    officer_card(ui,OFFICER_SHORT,869);
    bool ready = day_police_ready(d);
    bool room = day_can_credit(d,police_gift);
    if (ui->draw) {
        DrawRectangleRounded((Rectangle){194,492,892,124},.3f,12,UI_SEA);
        int served = (d->wishes[OFFICER_TALL].served > 0) + (d->wishes[OFFICER_SHORT].served > 0);
        bool worked = d->work_done[OFFICER_TALL] || d->work_done[OFFICER_SHORT];
        caption(ui,"First shift",475,516,500,30,UI_HONEY);
        caption(ui,TextFormat("Serve both officers: %d/2     Claim either job: %d/1",served,worked),
                475,554,530,24,served == 2 && worked ? UI_KELP : UI_CREAM);
        caption(ui,TextFormat("+%d coins     +%d XP     +%d jelly",police_gift.coins,police_gift.xp,police_gift.jelly),
                475,590,520,25,UI_HONEY);
    }
    const char *label = d->police_reward ? "Gift claimed" : ready && !room ? "Balance full" : "Claim gift";
    ui_bar_button(ui,UI_GREEN,(Rectangle){762,520,296,68},label,(Action){ACT_POLICE_CLAIM,0},ready && room);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1112,114},80,NULL,(Action){ACT_CLOSE,0},true);
}
