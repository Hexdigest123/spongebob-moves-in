#include "ui/widgets.h"
#include "core/level.h"

#include <stddef.h>

static int eta(int ticks, bool fast)
{
    return fast ? (ticks+19)/20 : ticks;
}

static const char *status(TikiTrip trip, bool fast)
{
    switch (trip.phase) {
    case TIKI_ARRIVING: return TextFormat("Arriving  %s",ui_countdown(trip.ticks));
    case TIKI_EXPLORE: return trip.visitor == SQUIDWARD ? "Start chorus" : "Ready to sing";
    case TIKI_SING: return TextFormat("Chorus  %s",ui_countdown(eta(trip.ticks,fast && trip.visitor == SPONGEBOB)));
    case TIKI_READY: return "Reward ready!";
    case TIKI_RETURN: return TextFormat("Heading home  %s",ui_countdown(trip.ticks));
    default: return trip.cooldown ? TextFormat("Cooldown  %s",ui_countdown(eta(trip.cooldown,fast))) : "Choose a visitor";
    }
}

static void line(const Ui *ui, float x, float y, const char *text, float size, float width, Color color)
{
    if (!ui->draw) return;
    Font font = ui->art->title;
    ui_text(ui,font,text,(Vector2){x,y},ui_fit(font,text,size,width),color);
}

void tiki_button(Ui *ui)
{
    TikiTrip trip = ui->game->day.tiki;
    Rectangle v = view_bounds();
    ui_bar_button(ui,trip.phase == TIKI_READY ? UI_GREEN : UI_BLUE,(Rectangle){22+v.x,591-v.y,316,100},
                  NULL,(Action){ACT_TIKI_PANEL,0},true);
    if (!ui->draw) return;
    ui_image(ui,ui->art->ui[UI_MUSIC_ON],(Rectangle){27+v.x,598-v.y,84,84},WHITE,true);
    line(ui,213+v.x,623-v.y,"Music Grove",32,192,UI_CREAM);
    line(ui,213+v.x,656-v.y,status(trip,ui->game->fast),23,192,UI_HONEY);
}

static int selected_guest(const Game *g)
{
    return g->tiki_guest == SQUIDWARD ? SQUIDWARD : SPONGEBOB;
}

static const char *guest_blocker(const Game *g, int who)
{
    const FirstDay *d = &g->day;
    if (!day_present(d,who)) return who == SQUIDWARD ? "Build his house" : "Build the Pineapple";
    if (enjoying_meal(g,who)) return "Finishing a meal";
    if (g->receiving[who].left) return "Enjoying a gift";
    if (lagoon_busy(d,who)) return "At Goo Lagoon";
    if (outing_busy(d,who)) return outing_defs[d->outing.kind].name;
    if (school_busy(d,who)) return d->school.kind == FIELD_TRIP ? "On a field trip" : "With Mrs. Puff";
    if (season_busy(g,who)) return season_busy(g,who);
    if (who == SPONGEBOB) {
        int trip = day_trip(d,who);
        if (trip >= 0) return d->trips[trip].ticks ? "Jellyfishing" : "Collect his catch";
        if (day_sparring(d)) return "Sparring with Sandy";
        if (d->leash.ticks) return d->leash.kind == LEASH_GARY ? "Walking Gary" : "Walking a jellyfish";
        if (d->work[who].phase == WORK_READY) return "Collect dance reward";
        if (day_job(d,who).phase == WORK_READY) return "Collect his reward";
        if (day_working(d,who)) return day_outfit_job(d,who) >= 0 ? "At work" : "Jellyfish Dance";
    } else {
        if (g->clarinet_left) return "Playing clarinet";
        if (day_tuxedo_running(d)) return "Looking for his tuxedo";
        if (d->tuxedo.phase == WORK_READY) return "Collect his tuxedo";
        if (d->work[who].phase == WORK_READY) return "Collect parade reward";
        if (day_job(d,who).phase == WORK_READY) return "Collect his reward";
        if (day_working(d,who)) return day_outfit_job(d,who) >= 0 ? "At work" : "Clarinet parade";
    }
    if (d->visits[who] || !resident_available(g,who)) return "Visiting home";
    return NULL;
}

const char *tiki_visit_blocker(const Game *g)
{
    if (g->day.tiki.phase != TIKI_HOME) return "Visit in progress";
    return guest_blocker(g,selected_guest(g));
}

static void guest_card(Ui *ui, float x, int who)
{
    Rectangle card = {x,525,211,153};
    bool hover = ui_hover(ui,card);
    if (hover) ui->act = (Action){ACT_TIKI_CHOOSE,who};
    if (!ui->draw) return;
    bool selected = selected_guest(ui->game) == who;
    const char *busy = guest_blocker(ui->game,who);
    DrawRectangleRounded(card,.2f,10,UI_SEA);
    DrawRectangleRoundedLinesEx(card,.2f,10,selected ? 5 : 3,hover ? WHITE : selected ? UI_HONEY : UI_BARK);
    tiki_portrait(ui,who,(Rectangle){x+60,533,91,77});
    if (selected) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x+157,532,45,45},WHITE,true);
    line(ui,x+105,626,resident_names[who],28,191,selected ? UI_HONEY : UI_CREAM);
    line(ui,x+105,655,busy ? busy : "Available",21,191,busy ? UI_CORAL : UI_KELP);
}

static void chorus(Ui *ui, TikiTrip trip)
{
    bool choosing = trip.phase == TIKI_HOME;
    if (choosing) {
        line(ui,284,495,"Choose a visitor",32,420,UI_CREAM);
        guest_card(ui,66,SPONGEBOB);
        guest_card(ui,292,SQUIDWARD);
    }
    if (!ui->draw) return;
    Rectangle card = choosing ? (Rectangle){523,525,281,153} : (Rectangle){66,537,738,141};
    DrawRectangleRounded(card,.25f,10,UI_SEA);
    DrawRectangleRoundedLinesEx(card,.25f,10,3,UI_BARK);
    bool fast = ui->game->fast;
    if (!choosing) {
        DrawLineEx((Vector2){456,554},(Vector2){456,661},2,ColorAlpha(UI_AQUA,.5f));
        tiki_portrait(ui,trip.visitor,(Rectangle){77,545,115,124});
        line(ui,319,568,resident_names[trip.visitor],35,252,UI_CREAM);
        line(ui,319,609,status(trip,fast),25,252,UI_AQUA);
    }
    int met = 0;
    for (int i = 0; i < TIKI_COUNT; ++i) met += (trip.met >> i) & 1;
    line(ui,choosing ? 664 : 319,choosing ? 495 : 646,TextFormat("Singers met   %d / %d",met,TIKI_COUNT),22,252,
         met == TIKI_COUNT ? UI_KELP : UI_HONEY);

    float center = choosing ? 664 : 630;
    line(ui,center,564,"Tiki chorus",32,260,UI_CREAM);
    int visitor = choosing ? selected_guest(ui->game) : trip.visitor;
    int seconds = tiki_duration(visitor)/SIM_HZ;
    const char *duration = visitor == SQUIDWARD ? TextFormat("%d min at any speed",seconds/60) :
                           fast ? TextFormat("%d sec at 20x",seconds/20) : TextFormat("%d min at 1x",seconds/60);
    line(ui,center,604,duration,23,260,UI_AQUA);
    const UiImage icons[] = {UI_COINS,UI_XP,UI_JELLY};
    const int amounts[] = {tiki_reward.coins,tiki_reward.xp,tiki_reward.jelly};
    for (int i = 0; i < 3; ++i) {
        float x = center-42+86*(i-1);
        ui_image(ui,ui->art->ui[icons[i]],(Rectangle){x,626,38,38},WHITE,false);
        line(ui,x+63,645,TextFormat("+%d",amounts[i]),25,49,UI_HONEY);
    }
}

void tiki_panel(Ui *ui)
{
    const Game *g = ui->game;
    TikiTrip trip = g->day.tiki;
    float top = trip.phase == TIKI_HOME ? 457 : 508;
    Rectangle panel = {35,top,1210,708-top};
    ui_block(ui,panel);
    ui_panel(ui,panel);
    chorus(ui,trip);
    Rectangle button = {835,541,356,78};
    const char *hint = NULL;
    switch (trip.phase) {
    case TIKI_HOME: {
        const char *busy = tiki_visit_blocker(g);
        line(ui,1013,503,"Music Grove",34,318,UI_CREAM);
        const char *send = TextFormat("Send %s",resident_names[selected_guest(g)]);
        ui_activity_button(ui,UI_GREEN,button,send,(Action){ACT_TIKI_VISIT,0},!busy,
                           eta(trip.cooldown,g->fast));
        hint = busy ? "Choose another visitor or wait" :
               selected_guest(g) == SQUIDWARD ? "Canoe past the singing Tikis" : "Meet the singers on both banks";
        break;
    }
    case TIKI_EXPLORE:
        ui_bar_button(ui,UI_GREEN,button,"Start chorus",(Action){ACT_TIKI_START,0},true);
        ui_bar_button(ui,UI_BLUE,(Rectangle){850,620,326,62},"Send him home",(Action){ACT_TIKI_RETURN,0},true);
        break;
    case TIKI_READY: {
        bool room = day_can_credit(&g->day,tiki_reward);
        ui_bar_button(ui,UI_GREEN,button,room ? "Collect reward" : "Balance full",
                      (Action){ACT_TIKI_CLAIM,0},room);
        hint = TextFormat("%s goes home after you collect",resident_names[trip.visitor]);
        break;
    }
    default:
        ui_bar_button(ui,UI_BLUE,button,trip.phase == TIKI_SING ? "Watch chorus" : "Watch trip",
                      (Action){ACT_CLOSE,0},true);
        hint = trip.phase == TIKI_ARRIVING ? "Start the chorus when he arrives" :
               trip.phase == TIKI_RETURN ? "Catch him back in town" :
               trip.visitor == SQUIDWARD ? "He paddles down the channel" : "Come back anytime to collect";
        break;
    }
    if (hint) line(ui,1013,648,hint,23,364,UI_CREAM);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1225,top+18},66,NULL,(Action){ACT_CLOSE,0},true);
}
