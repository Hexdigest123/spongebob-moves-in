#include "ui/widgets.h"
#include "core/level.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

const char *errand_name(const FirstDay *day, int who)
{
    int job = day_outfit_job(day,who);
    return job >= 0 ? outfit_job_defs[job].name :
           who == SQUIDWARD && day->tuxedo.phase != WORK_IDLE ? "Look for Old Tuxedo" : work_name(who);
}

static const OutfitJobDef *shown_job(const Game *g)
{
    return g->outfit_job ? &outfit_job_defs[g->outfit_job-1] : NULL;
}

static const char *outfit_place(const OutfitJobDef *job)
{
    if (job->place == JOB_WANDER) return "Around town";
    if (job->place == SQUIDWARD_LOT) return "At Squidward's house";
    const char *name = catalog[job->place == JOB_KRUSTY_KRAB ? KRUSTY_KRAB : lot_kinds[job->place]].name;
    return TextFormat(strstr(name,"'s ") ? "At %s" : "At the %s",name);
}

static void street_scene(const Ui *ui, int who, float beat)
{
    const Art *art = ui->art;
    float sway = sinf(beat);
    DrawEllipseV((Vector2){476,416},89,16,ColorAlpha(UI_AQUA,.3f));
    switch (who) {
    case GENE: case MAN_RAY: {
        bool critic = who == GENE && ui->game->critic_preview;
        ui_image(ui,art->objects[critic ? KRUSTY_KRAB : who == GENE ? CINEMA : JAIL],
                 critic ? (Rectangle){352,209,197,188} : (Rectangle){361,218,191,188},WHITE,true);
        Rectangle box = {critic ? 469 : 445,271,153,154}; // Room for the clipboard.
        if (art->cast) draw_actor(art,PREVIEW_JOB,box,true,WHITE);
        else ui_image(ui,art->people[who],box,WHITE,true);
        break;
    }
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
    case FRANK: case MARTHA: case TOMMY: case JOHN: case SUSIE: case TYLER: case SOPHIE: case BOB:
        ui_image(ui,art->objects[lot_kinds[day_home_lot(who)]],(Rectangle){353,212,160,194},WHITE,true);
        draw_actor(art,who,(Rectangle){478,268+3*sway,84,152},true,WHITE);
        break;
    case BILL: case LENNY:
        ui_image(ui,art->objects[KRUSTY_KRAB],(Rectangle){354,222,176,176},WHITE,true);
        draw_actor(art,who,(Rectangle){484,266+3*sway,74,154},true,WHITE);
        ui_image(ui,art->food[BURGER],(Rectangle){415,340-4*sway,74,74},WHITE,true);
        break;
    case SQUILLIAM:
        draw_actor(art,PREVIEW_JOB,(Rectangle){420,228,85,192},false,WHITE);
        break;
    case KEVIN:
        ui_image(ui,art->objects[JELLY_STAND],(Rectangle){352,186,248,218},WHITE,true);
        draw_actor(art,PREVIEW_JOB,(Rectangle){448,270,46,150},false,WHITE);
        break;
    case REG:
        ui_image(ui,art->objects[SALTY_SPITOON],(Rectangle){438,206,140,204},WHITE,true);
        draw_actor(art,PREVIEW_JOB,(Rectangle){388,272,84,150},false,WHITE);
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

// He stands in front of the place, dressed for it. A new row in outfit_job_defs needs nothing else.
static void outfit_scene(const Ui *ui, const OutfitJobDef *job)
{
    const Art *art = ui->art;
    int who = outfit_defs[job->outfit].who;
    DrawEllipseV((Vector2){476,416},96,16,ColorAlpha(UI_AQUA,.35f));
    if (job->place == JOB_WANDER) {
        ui_image(ui,art->objects[REEF_ARCH],(Rectangle){375,232,186,154},WHITE,true);
        ui_image(ui,art->objects[SIGN],(Rectangle){368,315,97,102},WHITE,true);
    } else {
        int kind = job->place == JOB_KRUSTY_KRAB ? KRUSTY_KRAB : lot_kinds[job->place];
        ui_image(ui,art->objects[kind],(Rectangle){353,212,196,194},WHITE,true);
    }
    outfit_portrait(ui,who,job->outfit,(Rectangle){468,262,116,162},WHITE);
}

static void scene(const Ui *ui, int who, bool spar, bool movie)
{
    const OutfitJobDef *outfit = shown_job(ui->game);
    bool dance = who == SPONGEBOB && !outfit;
    const Art *art = ui->art;
    Color rim = dance ? UI_AQUA : UI_HONEY;
    DrawCircleV((Vector2){476,327},138,rim);
    DrawCircleV((Vector2){476,327},132,UI_SEA);
    if (outfit) {
        outfit_scene(ui,outfit);
        return;
    }
    if (who == PATRICK && ui->game->stash_preview) {
        float t = (ui->game->clock.ticks%120+ui->game->clock.remainder)/120.f;
        float peek = .5f-.5f*cosf(2*PI*t);
        DrawEllipseV((Vector2){472,395},105,19,ColorAlpha(UI_AQUA,.35f));
        ui_image(ui,ui_person(ui,PATRICK),(Rectangle){465,270-40*peek,113,139},WHITE,true);
        ui_image(ui,art->objects[ROCK_HOME],(Rectangle){350,245,200,165},WHITE,true);
        ui_image(ui,art->food[SEA_SALT],(Rectangle){499,347-18*peek,75,75},WHITE,true);
        return;
    }
    if (who == SQUIDWARD && ui->game->tuxedo_preview) {
        // He pictures it while he stands at home.
        float bob = 3*sinf((ui->game->clock.ticks%120+ui->game->clock.remainder)/120.f*2*PI);
        DrawEllipseV((Vector2){472,413},105,17,ColorAlpha(UI_AQUA,.35f));
        ui_image(ui,art->objects[MOAI],(Rectangle){347,228,152,190},WHITE,true);
        outfit_portrait(ui,SQUIDWARD,outfit_worn(&ui->game->day,SQUIDWARD),(Rectangle){466,262,66,160},WHITE);
        DrawCircleV((Vector2){532,292+bob*.5f},5,UI_AQUA);
        DrawCircleV((Vector2){539,279+bob*.7f},7,UI_AQUA);
        DrawCircleV((Vector2){562,236+bob},45,UI_AQUA);
        DrawCircleV((Vector2){562,236+bob},41,(Color){22,87,117,255});
        outfit_portrait(ui,SQUIDWARD,OUTFIT_TUXEDO,(Rectangle){537,199+bob,50,74},WHITE);
        return;
    }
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
    ui_figure(ui,who,(Rectangle){500,304,dance ? 118 : 142,151},WHITE);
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
    bool stash = who == PATRICK && g->stash_preview, critic = who == GENE && g->critic_preview;
    bool tuxedo = who == SQUIDWARD && g->tuxedo_preview, prize = stash || tuxedo;
    const OutfitJobDef *outfit = shown_job(g);
    int total = outfit ? outfit->ticks : movie ? MOVIE_TICKS : stash ? STASH_TICKS : critic ? CRITIC_TICKS :
                tuxedo ? TUXEDO_TICKS : work_duration(who);
    const char *location = outfit ? outfit_place(outfit) :
                           stash ? "Under Patrick's Rock" : critic ? "At the Krusty Krab" :
                           tuxedo ? "At Squidward's house" :
                           movie || who == GENE ? "At Reef Cinema" :
                           who == MAN_RAY ? "At the Jail" :
                           is_officer(who) ? "At the Police Station" :
                           who == LARRY ? "At the Gym" :
                           who == PUFF ? "At Mrs. Puff's house" :
                           who == KEVIN ? "At Kevin's stand" : who == REG ? "At the Salty Spitoon" :
                           is_household(who) ? TextFormat("At %s's house",resident_names[who]) :
                           who == PLANKTON ? "By the Chum Bucket" :
                           who == KRABS || who == BILL || who == LENNY ? "At the Krusty Krab" : who == SPONGEBOB ? "At the Pineapple" :
                           who == PATRICK ? "At Patrick's Rock" : spar ? "By the Treedome" : "Around town";
    Font f = ui->art->title;
    bool choosing = who == SANDY && job.phase == WORK_IDLE;
    const char *names = spar ? "Sandy & SpongeBob" : resident_names[who];
    ui_text(ui,f,names,(Vector2){788,prize ? 208 : choosing ? 220 : 229},ui_fit(f,names,44,292),UI_CREAM);
    if (!choosing) ui_text(ui,f,location,(Vector2){788,prize ? 248 : 275},29,UI_AQUA);
    if (stash) {
        ui_image(ui,ui->art->food[SEA_SALT],(Rectangle){650,263,40,40},WHITE,true);
        ui_text(ui,f,"+1 Sea Salt Ice Cream",(Vector2){809,283},24,UI_HONEY);
    }
    if (tuxedo) {
        const char *name = outfit_defs[OUTFIT_TUXEDO].name;
        outfit_icon(ui,who,OUTFIT_TUXEDO,(Rectangle){652,262,40,40},WHITE);
        ui_text(ui,f,name,(Vector2){809,283},ui_fit(f,name,24,230),UI_HONEY);
    }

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

    bool notes = critic && job.phase == WORK_OUTSIDE; // A few seconds, whatever the speed.
    if (!notes && (job.phase == WORK_INSIDE || job.phase == WORK_OUTSIDE || job.phase == WORK_SPAR)) {
        Rectangle bar = {653,417,166,16};
        DrawRectangleRounded(bar,1,10,ColorAlpha(WHITE,.28f));
        bar.width *= 1-job.ticks/(float)total;
        if (bar.width > 0) DrawRectangleRounded(bar,1,10,UI_KELP);
        const char *remaining = ui_countdown(ui_job_eta(g,job.ticks));
        ui_text(ui,f,remaining,(Vector2){876,423},ui_fit(f,remaining,36,100),UI_HONEY);
    } else {
        const char *time = g->fast ? TextFormat("%s at 20x",ui_countdown(ui_job_eta(g,total))) :
                                    TextFormat("%d min",total/(60*SIM_HZ));
        bool ready = job.phase == WORK_READY || job.phase == WORK_SPAR_READY;
        const char *label = ready ? "Reward ready!" : notes ? "Taking notes..." :
                            job.phase == WORK_SPAR_GOING ? "Meeting up..." :
                            job.phase == WORK_GOING ? "On the way..." : time;
        ui_text(ui,f,label,(Vector2){788,422},34,ready ? UI_KELP : UI_HONEY);
    }
}

static const char *busy_reason(const Game *g, int who, bool unlocked)
{
    const FirstDay *day = &g->day;
    if (!unlocked) return "unavailable";
    if (g->meals[who].left) return "eating";
    if (g->receiving[who].left) return "enjoying a gift";
    if (g->celebration_left[who]) return "celebrating";
    int trip = day_trip(day,who);
    if (trip >= 0) return day->trips[trip].ticks ? "jellyfishing" : "catch ready";
    if (beach_busy(day,who)) return day->beach.travel == BEACH_APPROACH ? "walking to sign" : "at Goo Lagoon";
    if (tiki_busy(day,who)) return "at Ticki Tacka";
    if (lagoon_busy(day,who)) return "at Goo Lagoon";
    if (who == SPONGEBOB && day->leash.ticks) return "out on a walk";
    if (school_busy(day,who)) return "with Mrs. Puff";
    if (outing_busy(day,who)) return outing_defs[day->outing.kind].name;
    if (contest_member(day,who)) return "Grill contest";
    if (allowance_member(day,who)) return "Weekly allowance";
    bool outfit = day_outfit_job(day,who) >= 0;
    if (day_working(day,who)) return outfit ? "at work" : "dancing";
    if (day_job(day,who).phase == WORK_READY) return outfit ? "reward ready" : "dance reward ready";
    if (day->visits[who] || !resident_available(g,who)) return "visiting home";
    return NULL;
}

void work_panel(Ui *ui)
{
    const Game *g = ui->game;
    int who = g->worker;
    const FirstDay *day = &g->day;
    const OutfitJobDef *outfit = shown_job(g);
    int row = g->outfit_job-1;
    if (!outfit && !day_work_unlocked(day,who)) return;
    bool movie = who == DAVE && g->movie_preview;
    bool stash = who == PATRICK && g->stash_preview, critic = who == GENE && g->critic_preview;
    bool tuxedo = who == SQUIDWARD && g->tuxedo_preview;
    IndoorJob job = day_job(day,who);
    int rest = outfit && day->outfit_jobs[row].phase == WORK_IDLE ? day->outfit_jobs[row].ticks : 0;
    // Alternative assignments share a work slot, not a reward or cooldown.
    bool other = job.phase != WORK_IDLE && (day_outfit_job(day,who) != row ||
                                           (who == DAVE && movie != (day->movie != 0)) ||
                                           (who == PATRICK && stash != (day->stash != 0)) ||
                                           (who == GENE && critic != (day->critic.phase != 0)) ||
                                           (who == SQUIDWARD && tuxedo != (day->tuxedo.phase != WORK_IDLE)));
    if (other) job = (IndoorJob){0};
    int phase = job.phase;
    bool choosing = who == SANDY && phase == WORK_IDLE;
    bool spar = (choosing && g->spar_preview) || phase == WORK_SPAR_GOING ||
                phase == WORK_SPAR || phase == WORK_SPAR_READY;
    Payout paid = outfit ? outfit->reward : movie ? movie_reward() : stash ? stash_reward() : critic ? critic_reward :
                  tuxedo ? tuxedo_reward() : spar ? spar_reward() : work_reward(who);
    int cooldown = outfit ? rest : movie ? day->movie_cooldown : stash ? day->stash_cooldown :
                   critic ? day->critic.cooldown : tuxedo ? 0 : day_work_cooldown(day,who,spar);
    cooldown = ui_job_eta(g,cooldown);
    if (ui->draw) {
        ui_panel(ui,(Rectangle){258,113,764,506});
        ui_plank(ui,(Rectangle){407,74,466,84});
        const char *title = outfit ? outfit->name : movie ? "Popcorn outing" : stash ? "Secret ice cream" :
                            critic ? CRITIC_TASK : tuxedo ? "Look for Old Tuxedo" : work_name(who);
        float size = ui_fit(ui->art->title,title,46,403);
        if (size < 32) outfit_label(ui,title,(Vector2){640,112},31,403,UI_CREAM);
        else ui_text(ui,ui->art->title,title,(Vector2){640,113},size,UI_CREAM);
        Rectangle card = {307,176,666,304};
        DrawRectangleRounded(card,.2f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(card,.2f,12,4,UI_BARK);
        scene(ui,who,spar,movie);
        details(ui,who,spar,movie,job,paid);
    }
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1002,129},82,NULL,(Action){ACT_CLOSE,0},true);
    if (choosing) {
        ui_activity_button(ui,spar ? UI_BLUE : UI_GREEN,(Rectangle){636,247,104,48},
                           "Solo",(Action){ACT_SPAR_PREVIEW,0},true,ui_job_eta(g,day_work_cooldown(day,SANDY,false)));
        ui_activity_button(ui,spar ? UI_GREEN : UI_BLUE,(Rectangle){746,247,194,48},
                           "With SpongeBob",(Action){ACT_SPAR_PREVIEW,1},true,ui_job_eta(g,day_work_cooldown(day,SANDY,true)));
    }
    Rectangle button = {465,501,350,73};
    if (movie && day_present(day,PATRICK)) {
        button.x = 308;
        ui_bar_button(ui,UI_BLUE,(Rectangle){666,501,308,73},"Movie night for two",
                      (Action){ACT_OUTING_PANEL,0},true);
    }
    if (other) {
        const char *task = who == DAVE && day->movie ? "Popcorn outing" :
                           who == PATRICK && day->stash ? "Secret ice cream" :
                           who == GENE && day->critic.phase ? CRITIC_TASK :
                           who == SQUIDWARD && day->tuxedo.phase != WORK_IDLE ? "Tuxedo search" : errand_name(day,who);
        const char *status = day_job(day,who).phase == WORK_READY ? "reward ready" : "in progress";
        if (day_outfit_job(day,who) >= 0) button = (Rectangle){348,501,584,73}; // Its name is longer.
        ui_activity_button(ui,UI_GREEN,button,TextFormat("%s: %s",task,status),
                           (Action){ACT_BLOCK,0},false,cooldown);
    } else if (phase == WORK_READY || phase == WORK_SPAR_READY) {
        bool room = day_can_credit(day,paid);
        bool full = stash && !city_batch_fits(g->city,day,SEA_SALT);
        ui_bar_button(ui,UI_GREEN,button,full ? "Pantry full" : room ? "Claim reward" : "Balance full",
                      outfit ? (Action){ACT_OUTFIT_JOB_CLAIM,row} :
                      (Action){stash ? ACT_STASH_CLAIM : critic ? ACT_CRITIC_CLAIM :
                               tuxedo ? ACT_TUXEDO_CLAIM : ACT_WORK_CLAIM,who},
                      room && !full && (!critic || critic_returned(g)));
    } else if (who == SPONGEBOB && day_sparring(day)) {
        ui_bar_button(ui,UI_BLUE,button,"Sparring with Sandy",(Action){ACT_SPAR_PANEL,SANDY},true);
    } else if (day_working(day,who)) {
        ui_bar_button(ui,UI_BLUE,button,g->work_return == POLICE_PANEL ? "Back to station" :
                      g->work_return == CINEMA_PANEL ? "Back to cinema" :
                      g->work_return == JAIL_PANEL ? "Back to Jail" :
                      g->work_return == PASSPORT_PANEL ? "Back to Passport" :
                      g->work_return == WARDROBE_PANEL ? "Back to outfits" :
                      g->work_return == WORKSHOP_PANEL ? "Back to Workshop" : "Back to town",
                      (Action){ACT_CLOSE,0},true);
    } else {
        int actor = who;
        const char *busy = busy_reason(g,actor,outfit ? day_outfit_job_open(day,row) : day_work_unlocked(day,actor));
        if (spar && !busy) {
            actor = SPONGEBOB;
            busy = busy_reason(g,actor,day_work_unlocked(day,actor));
        }
        const char *start = outfit ? "Start" : stash ? "Search under rock" : movie ? "Start outing" :
                            critic ? "Start inspection" : tuxedo ? "Search the house" :
                            who == GENE ? "Start writing" :
                            who == MAN_RAY ? "Start visit" :
                            who == KRABS ? "Start counting" : who == SPONGEBOB ? "Start dancing" :
                            spar ? "Spar with SpongeBob" : choosing ? "Start solo" : "Start";
        if (busy) busy = TextFormat("%s: %s",resident_names[actor],busy);
        ActionType action = stash ? ACT_STASH_START : movie ? ACT_MOVIE_START :
                            critic ? ACT_CRITIC_START : tuxedo ? ACT_TUXEDO_START :
                            spar ? ACT_SPAR_START : ACT_WORK_START;
        ui_activity_button(ui,UI_GREEN,button,busy ? busy : start,
                           outfit ? (Action){ACT_OUTFIT_JOB_START,row} : (Action){action,who},!busy,cooldown);
    }
}
