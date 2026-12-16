#include "ui/widgets.h"
#include "core/level.h"

#include <math.h>
#include <stddef.h>

static void figure(Texture2D tex, Rectangle box, bool mirror)
{
    DrawTexturePro(tex,(Rectangle){0,0,mirror ? -tex.width : tex.width,tex.height},
                   box,(Vector2){0},0,WHITE);
}

static void street_scene(const Ui *ui, int who, float beat)
{
    const Art *art = ui->art;
    float sway = sinf(beat);
    DrawEllipseV((Vector2){476,416},89,16,ColorAlpha(UI_AQUA,.3f));
    switch (who) {
    case OFFICER_TALL: case OFFICER_SHORT: {
        ui_image(ui,art->objects[POLICE_STATION],(Rectangle){362,217,207,187},WHITE,true);
        Rectangle body = {462,who == OFFICER_TALL ? 276 : 310,122,who == OFFICER_TALL ? 148 : 114};
        if (art->cast) draw_actor(art,who,body,true,WHITE);
        else ui_image(ui,art->people[who],body,WHITE,true);
        break;
    }
    case BOT_RED: case BOT_GREEN: case BOT_BLUE:
        draw_actor(art,PREVIEW_JOB,(Rectangle){375,222,202,202},false,WHITE);
        break;
    case LARRY:
        ui_image(ui,art->objects[GYM],(Rectangle){358,216,222,186},WHITE,true);
        draw_actor(art,LARRY,(Rectangle){427,269+3*sway,151,158},true,WHITE);
        break;
    case PUFF:
        ui_image(ui,art->objects[PUFF_HOME],(Rectangle){350,212,218,191},WHITE,true);
        draw_actor(art,PUFF,(Rectangle){416,298+4*sway,134,134},false,WHITE);
        ui_image(ui,art->objects[GAS_LAMP],(Rectangle){356,307,61,126},WHITE,true);
        break;
    case DAVE:
        ui_image(ui,art->objects[REEF_ARCH],(Rectangle){375,232,186,154},WHITE,true);
        ui_image(ui,art->objects[SIGN],(Rectangle){368,315,97,102},WHITE,true);
        routine_preview(ui->game,art,who,(Rectangle){459,253,81,167});
        break;
    case PATRICK:
        ui_image(ui,art->lifted_rock,(Rectangle){398,194+7*sway,156,141},WHITE,true);
        draw_lift(ui->game,art,(Rectangle){426,312+7*sway,100,120},WHITE,true);
        break;
    case SQUIDWARD:
        draw_clarinet(ui->game,art,(Rectangle){403,234+4*sway,84,191},WHITE,true);
        break;
    case PLANKTON:
        ui_image(ui,art->objects[CHUM_BUCKET],(Rectangle){372,218,122,184},WHITE,true);
        draw_actor(art,PREVIEW_JOB,(Rectangle){467,269,92,151},false,WHITE);
        break;
    case JUDY:
        routine_preview(ui->game,art,who,(Rectangle){408,231,96,189});
        break;
    case HARRY:
        DrawEllipseV((Vector2){533,323},58,105,UI_HONEY);
        DrawEllipseV((Vector2){533,323},51,98,UI_AQUA);
        draw_actor(art,PREVIEW_JOB,(Rectangle){500,249,70,146},true,WHITE);
        routine_preview(ui->game,art,who,(Rectangle){367,236,94,189});
        break;
    }
}

static void scene(const Ui *ui, int who, bool spar, bool movie)
{
    bool dance = who == SPONGEBOB;
    const Art *art = ui->art;
    Color rim = dance ? UI_AQUA : UI_HONEY;
    DrawCircleV((Vector2){476,327},138,rim);
    DrawCircleV((Vector2){476,327},132,UI_SEA);
    if (movie) {
        ui_image(ui,art->objects[CINEMA],(Rectangle){350,211,222,221},WHITE,true);
        ui_image(ui,art->people[DAVE],(Rectangle){512,290,108,165},WHITE,true);
        return;
    }
    if (who == SANDY) {
        draw_karate_preview(ui->game,art,spar);
        return;
    }
    float beat = (ui->game->clock.ticks % SIM_HZ)*(2*PI/SIM_HZ);
    if (!dance && who != KRABS) {
        street_scene(ui,who,beat);
        return;
    }
    ui_image(ui,art->objects[dance ? PINEAPPLE : KRUSTY_KRAB],
             (Rectangle){351,214,220,211},WHITE,true);
    figure(art->people[who],(Rectangle){500,304,dance ? 118 : 142,151},false);
    if (dance) {
        draw_jelly((Vector2){381,236},52,-19,beat,JELLY_PINK,1);
        draw_jelly((Vector2){567,244},42,17,beat+2,JELLY_LILAC,1);
    } else {
        ui_image(ui,art->ui[UI_COINS],(Rectangle){362,211,64,64},WHITE,true);
        ui_image(ui,art->ui[UI_COINS],(Rectangle){422,195,43,43},WHITE,true);
    }
}

static void details(const Ui *ui, int who, bool spar, bool movie, IndoorJob job, Payout paid)
{
    const Game *g = ui->game;
    int total = movie ? MOVIE_TICKS : work_duration(who);
    const char *location = movie ? "At Reef Cinema" :
                           is_officer(who) ? "At the Police Station" :
                           who == LARRY ? "At the Gym" :
                           who == PUFF ? "At Mrs. Puff's house" :
                           who == PLANKTON ? "By the Chum Bucket" :
                           who == KRABS ? "At the Krusty Krab" : who == SPONGEBOB ? "At the Pineapple" :
                           who == PATRICK ? "At Patrick's Rock" : spar ? "By the Treedome" : "Around town";
    Font f = ui->art->title;
    bool choosing = who == SANDY && job.phase == WORK_IDLE;
    const char *names = spar ? "Sandy & SpongeBob" : resident_names[who];
    ui_text(ui,f,names,(Vector2){788,choosing ? 220 : 229},ui_fit(f,names,44,292),UI_CREAM);
    if (!choosing) ui_text(ui,f,location,(Vector2){788,275},29,UI_AQUA);

    Rectangle strip = {646,306,284,72};
    DrawRectangleRounded(strip,1,12,UI_PARCH);
    bool pair = paid.coins || paid.jelly;
    if (pair) {
        ui_image(ui,ui->art->ui[paid.coins ? UI_COINS : UI_JELLY],(Rectangle){657,315,54,54},WHITE,true);
        ui_text(ui,f,TextFormat("+%d",paid.coins ? paid.coins : paid.jelly),(Vector2){739,340},35,UI_HONEY);
    }
    float x = pair ? 773 : 712;
    ui_image(ui,ui->art->ui[UI_XP],(Rectangle){x,314,56,56},WHITE,true);
    ui_text(ui,f,TextFormat("+%d XP",paid.xp),(Vector2){x+98,340},29,UI_CREAM);

    if (job.phase == WORK_INSIDE || job.phase == WORK_OUTSIDE || job.phase == WORK_SPAR) {
        Rectangle bar = {653,417,166,16};
        DrawRectangleRounded(bar,1,10,ColorAlpha(WHITE,.28f));
        bar.width *= 1-job.ticks/(float)total;
        if (bar.width > 0) DrawRectangleRounded(bar,1,10,UI_KELP);
        const char *remaining = ui_countdown((is_bot(who) || is_officer(who)) && g->fast ? (job.ticks+19)/20 : job.ticks);
        ui_text(ui,f,remaining,(Vector2){876,423},ui_fit(f,remaining,36,100),UI_HONEY);
    } else {
        const char *time = movie ? (g->fast ? "6 min at 20x" : "2 hours") :
                           total == 4*3600*SIM_HZ ? (g->fast ? "12 min at 20x" : "4 hours") :
                           g->fast ? TextFormat("%d sec at 20x",total/(20*SIM_HZ)) :
                                     TextFormat("%d min",total/(60*SIM_HZ));
        bool ready = job.phase == WORK_READY || job.phase == WORK_SPAR_READY;
        const char *label = ready ? "Reward ready!" :
                            job.phase == WORK_SPAR_GOING ? "Meeting up..." :
                            job.phase == WORK_GOING ? "On the way..." : time;
        ui_text(ui,f,label,(Vector2){788,422},34,ready ? UI_KELP : UI_HONEY);
    }
}

static const char *busy_reason(const Game *g, int who)
{
    const FirstDay *day = &g->day;
    if (!day_work_unlocked(day,who)) return "unavailable";
    if (g->meals[who].left) return "eating";
    if (g->celebration_left[who]) return "celebrating";
    int trip = day_trip(day,who);
    if (trip >= 0) return day->trips[trip].ticks ? "jellyfishing" : "catch ready";
    if (beach_busy(day,who)) return day->beach.travel == BEACH_APPROACH ? "walking to sign" : "at Goo Lagoon";
    if (tiki_busy(day,who)) return "at Ticki Tacka";
    if (lagoon_busy(day,who)) return "at Goo Lagoon";
    if (who == SPONGEBOB && day->leash.ticks) return "out on a walk";
    if (school_busy(day,who)) return "with Mrs. Puff";
    if (day_working(day,who)) return "dancing";
    if (day->work[who].phase == WORK_READY) return "dance reward ready";
    if (day->visits[who] || !resident_available(g,who)) return "visiting home";
    return NULL;
}

void work_panel(Ui *ui)
{
    const Game *g = ui->game;
    int who = g->worker;
    const FirstDay *day = &g->day;
    if (!day_work_unlocked(day,who)) return;
    bool movie = who == DAVE && g->movie_preview;
    IndoorJob job = day->work[who];
    // Both Dave actions share one slot. Only its owner can show progress or claim it.
    bool other = who == DAVE && job.phase != WORK_IDLE && movie != (day->movie != 0);
    if (other) job = (IndoorJob){0};
    int phase = job.phase;
    bool choosing = who == SANDY && phase == WORK_IDLE;
    bool spar = (choosing && g->spar_preview) || phase == WORK_SPAR_GOING ||
                phase == WORK_SPAR || phase == WORK_SPAR_READY;
    Payout paid = movie ? movie_reward() : spar ? spar_reward() : work_reward(who);
    if (ui->draw) {
        ui_panel(ui,(Rectangle){258,113,764,506});
        ui_plank(ui,(Rectangle){407,74,466,84});
        const char *title = movie ? "Popcorn outing" : work_name(who);
        ui_text(ui,ui->art->title,title,(Vector2){640,113},ui_fit(ui->art->title,title,46,403),UI_CREAM);
        Rectangle card = {307,176,666,304};
        DrawRectangleRounded(card,.2f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(card,.2f,12,4,UI_BARK);
        scene(ui,who,spar,movie);
        details(ui,who,spar,movie,job,paid);
    }
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1002,129},82,NULL,(Action){ACT_CLOSE,0},true);
    if (choosing) {
        ui_activity_button(ui,spar ? UI_BLUE : UI_GREEN,(Rectangle){636,247,104,48},
                           "Solo",(Action){ACT_SPAR_PREVIEW,0},true,day_work_cooldown(day,SANDY,false));
        ui_activity_button(ui,spar ? UI_GREEN : UI_BLUE,(Rectangle){746,247,194,48},
                           "With SpongeBob",(Action){ACT_SPAR_PREVIEW,1},true,day_work_cooldown(day,SANDY,true));
    }
    Rectangle button = {465,501,350,73};
    if (other) {
        const char *task = day->movie ? "Popcorn outing" : work_name(DAVE);
        const char *status = day->work[DAVE].phase == WORK_READY ? "reward ready" : "in progress";
        ui_activity_button(ui,UI_GREEN,button,TextFormat("%s: %s",task,status),
                           (Action){ACT_BLOCK,0},false,
                           movie ? day->movie_cooldown : day_work_cooldown(day,DAVE,false));
    } else if (phase == WORK_READY || phase == WORK_SPAR_READY) {
        bool room = day_can_credit(day,paid);
        ui_bar_button(ui,UI_GREEN,button,room ? "Claim reward" : "Balance full",
                      (Action){ACT_WORK_CLAIM,who},room);
    } else if (who == SPONGEBOB && day_sparring(day)) {
        ui_bar_button(ui,UI_BLUE,button,"Sparring with Sandy",(Action){ACT_SPAR_PANEL,SANDY},true);
    } else if (day_working(day,who)) {
        ui_bar_button(ui,UI_BLUE,button,g->work_return == POLICE_PANEL ? "Back to station" :
                      g->work_return == WORKSHOP_PANEL ? "Back to Workshop" : "Back to town",
                      (Action){ACT_CLOSE,0},true);
    } else {
        int actor = who;
        const char *busy = busy_reason(g,actor);
        if (spar && !busy) {
            actor = SPONGEBOB;
            busy = busy_reason(g,actor);
        }
        const char *start = movie ? "Start outing" :
                            who == KRABS ? "Start counting" : who == SPONGEBOB ? "Start dancing" :
                            spar ? "Spar with SpongeBob" : choosing ? "Start solo" : "Start";
        if (busy) busy = TextFormat("%s: %s",resident_names[actor],busy);
        ui_activity_button(ui,UI_GREEN,button,busy ? busy : start,
                           (Action){movie ? ACT_MOVIE_START : spar ? ACT_SPAR_START : ACT_WORK_START,who},!busy,
                           movie ? day->movie_cooldown : (is_bot(who) || is_officer(who)) && g->fast ?
                           (day_work_cooldown(day,who,spar)+19)/20 : day_work_cooldown(day,who,spar));
    }
}
