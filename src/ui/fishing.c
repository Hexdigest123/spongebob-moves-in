#include "ui/widgets.h"
#include "core/level.h"

#include <stdio.h>

static bool together(const FishingTrip *trip)
{
    return trip->members == ((1 << SPONGEBOB) | (1 << PATRICK));
}

static void caption(const Ui *ui, const char *label, float x, float y, float width, float size, Color ink)
{
    Font f = ui_font(&ui->art->body);
    size = ui_fit(f,label,size,width);
    Vector2 m = ui_measure(f,label,size);
    DrawTextEx(f,label,(Vector2){x-m.x/2,y-m.y/2},size,size*.02f,ink);
}

static void leader_card(Ui *ui, int who, float x)
{
    const Game *g = ui->game;
    bool selected = g->fisher == who;
    Rectangle card = {x-192,174,384,116};
    bool hover = ui_hover(ui,card);
    if (hover) ui->act = (Action){ACT_FISH_PANEL,who};
    if (!ui->draw) return;

    DrawRectangleRounded(card,.34f,12,selected ? UI_SEA : UI_PARCH);
    DrawRectangleRoundedLinesEx(card,.34f,12,selected || hover ? 5 : 3,
                                hover ? WHITE : selected ? UI_AQUA : UI_BARK);
    // The full figures were packed into narrow, power-of-two textures.
    Texture2D portrait = ui->art->people[who];
    float width = who == PATRICK ? 83 : 79;
    DrawTexturePro(portrait,(Rectangle){0,0,portrait.width,portrait.height},
                   (Rectangle){x-126-width/2,182,width,100},(Vector2){0},0,WHITE);
    if (selected)
        ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x+137,183,42,42},WHITE,true);
    ui_text(ui,ui->art->title,resident_names[who],(Vector2){x+31,210},34,
            selected ? UI_HONEY : UI_CREAM);
    int index = day_trip(&g->day,who);
    const char *status;
    if (index >= 0) {
        const FishingTrip *trip = &g->day.trips[index];
        status = TextFormat("%s   %s",trip->fields ? "Fields" : together(trip) ? "Together" : "Solo",
                            trip->ticks ? ui_countdown(ui_job_eta(g,trip->ticks)) : "Ready!");
    } else if (who == SPONGEBOB && day_sparring(&g->day)) status = "Sparring with Sandy";
    else if (tiki_busy(&g->day,who)) status = "At Ticki Tacka Town";
    else if (lagoon_busy(&g->day,who)) status = "At Goo Lagoon";
    else if (who == SPONGEBOB && g->day.leash.ticks) status = "Out on a walk";
    else if (who == PATRICK && g->day.builder) status = "Building";
    else if (outing_busy(&g->day,who)) status = outing_defs[g->day.outing.kind].name;
    else if (contest_member(&g->day,who)) status = "Grill contest";
    else if (season_task(&g->day,who)) status = season_busy(g,who);
    else if (day_working(&g->day,who)) status = work_name(who);
    else if (g->meals[who].left) status = "Eating";
    else if (g->receiving[who].left) status = "Enjoying a gift";
    else if (g->celebration_left[who]) status = "Celebrating";
    else if (!ui_activity_available(g,who)) status = "Visiting home";
    else status = selected ? "Trip leader" : "Available";
    caption(ui,status,x+31,252,238,25,selected ? UI_AQUA : UI_SEA);
}

static void offer(Ui *ui, float x, bool pair, bool enabled)
{
    int who = ui->game->fisher;
    int friend_id = who == SPONGEBOB ? PATRICK : SPONGEBOB;
    char label[48] = "Go solo";
    if (pair) snprintf(label,sizeof label,"Invite %s",resident_names[friend_id]);
    if (ui->draw) {
        Rectangle box = {x-192,314,384,194};
        DrawRectangleRounded(box,.2f,12,UI_PARCH);
        DrawRectangleRoundedLinesEx(box,.2f,12,3,UI_BARK);
        ui_image(ui,ui->art->ui[UI_JELLY],(Rectangle){x-157,324,58,58},WHITE,true);
        ui_text(ui,ui->art->title,pair ? "3 jelly" : "1 jelly",(Vector2){x-49,353},34,UI_HONEY);
        ui_image(ui,ui->art->ui[UI_XP],(Rectangle){x+17,324,58,58},WHITE,true);
        ui_text(ui,ui->art->title,pair ? "+4 XP" : "+2 XP",(Vector2){x+115,353},32,UI_CREAM);
        const char *time = ui->game->fast ? "6 sec at 20x" : "2 min";
        caption(ui,TextFormat("%s   %s",time,pair ? "Includes 1 teamwork jar" : "Solo trip"),
                x,402,348,24,UI_BARK);
    }
    ui_activity_button(ui,pair ? UI_GREEN : UI_BLUE,(Rectangle){x-159,427,318,65},label,
                       (Action){pair ? ACT_FISH_PAIR : ACT_FISH_SOLO,who},enabled,
                       ui_job_eta(ui->game,day_fish_cooldown(&ui->game->day,who,pair,false)));
}

static void assignment(Ui *ui, const FishingTrip *trip)
{
    const Game *g = ui->game;
    int who = g->fisher;
    int xp = together(trip) ? 4 : 2;
    if (ui->draw) {
        Rectangle box = {242,314,796,194};
        DrawRectangleRounded(box,.2f,12,UI_PARCH);
        DrawRectangleRoundedLinesEx(box,.2f,12,3,UI_BARK);
        DrawCircleV((Vector2){344,410},76,UI_SEA);
        float phase = (float)(g->clock.ticks % (SIM_HZ*3)) * (4*PI/(SIM_HZ*3));
        draw_jelly((Vector2){344,391},85,-12,phase,trip->color,1);
        Font f = ui->art->title;
        const char *crew = together(trip) ? "SpongeBob & Patrick" : resident_names[who];
        ui_text(ui,f,crew,(Vector2){716,350},35,UI_CREAM);
        if (trip->fields) {
            const char *status = trip->ticks ? TextFormat("Jellyfish Fields   %s",ui_countdown(ui_job_eta(g,trip->ticks))) :
                                 TextFormat("Jellyfish Fields   %d jelly   +%d XP",day_fish_yield(trip),xp);
            caption(ui,status,716,394,550,26,UI_SEA);
        } else if (trip->ticks) {
            caption(ui,g->fast ? "20x speed. Press Space to return to 1x." :
                                  "You can still drag meals to them in town.",716,393,540,24,UI_BARK);
            Rectangle bar = {465,446,364,20};
            DrawRectangleRounded(bar,1,10,UI_SEA);
            bar.width *= 1-trip->ticks/(float)FISH_TICKS;
            if (bar.width > 0) DrawRectangleRounded(bar,1,10,UI_AQUA);
            ui_text(ui,f,ui_countdown(ui_job_eta(g,trip->ticks)),(Vector2){916,454},40,UI_HONEY);
        } else {
            const char *result = trip->caught ? "Rare catch! +2 bonus jelly" :
                                 trip->color != JELLY_PINK ? "Rare one got away! Usual catch saved." :
                                 "Catch ready!";
            caption(ui,result,716,394,550,26,UI_SEA);
        }
    }
    if (trip->fields) {
        ui_bar_button(ui,UI_GREEN,(Rectangle){531,425,370,66},"Visit Jellyfish Fields",
                      (Action){ACT_FIELDS,who},true);
    } else if (!trip->ticks) {
        char label[40];
        int jars = day_fish_yield(trip);
        bool room = day_can_credit(&g->day,(Payout){0,xp,jars});
        snprintf(label,sizeof label,"Claim %d jelly   +%d XP",jars,xp);
        ui_bar_button(ui,UI_GREEN,(Rectangle){531,425,370,66},room ? label : "Balance full",
                      (Action){ACT_FISH_CLAIM,who},room);
    }
}

static void store(Ui *ui)
{
    const FirstDay *day = &ui->game->day;
    int left = lot_eta(ui->game,NET_LOT);
    bool unlocked = day_unlocked(day,NET_LOT);
    bool enough = day->kitchen.coins >= NET_PRICE;
    if (ui->draw) {
        Rectangle box = {242,151,796,357};
        DrawRectangleRounded(box,.12f,12,UI_PARCH);
        DrawRectangleRoundedLinesEx(box,.12f,12,3,UI_BARK);
        ui_image(ui,ui->art->objects[NET_STORE],(Rectangle){260,191,280,270},WHITE,true);
        ui_image(ui,ui->art->ui[UI_NET],(Rectangle){455,376,98,98},WHITE,true);
        ui_text(ui,ui->art->title,"Net Store",(Vector2){784,205},46,UI_HONEY);
        caption(ui,"One store gives both friends nets to keep.",784,261,453,25,UI_SEA);
        caption(ui,"2 min: 1 jelly +2 XP solo or 3 jelly +4 XP together.",784,299,452,25,UI_SEA);
        const char *hint = left ? TextFormat("Opens in %s. Click the site to finish with jelly.",ui_countdown(left)) :
                           !unlocked ? "Welcome Patrick and Squidward first." :
                           !enough ? TextFormat("Need %d more coins",NET_PRICE-day->kitchen.coins) :
                           TextFormat("Choose a spot in town. Build time: %s",ui_countdown(build_ticks(NET_LOT)));
        caption(ui,hint,784,367,446,25,UI_BARK);
    }
    Rectangle button = {598,400,372,72};
    if (left) ui_bar_button(ui,UI_BLUE,button,"Find site",(Action){ACT_FIND,NET_STORE},true);
    else ui_bar_button(ui,UI_GREEN,button,TextFormat("Place for %d coins",NET_PRICE),
                       (Action){ACT_LOT,NET_LOT},unlocked && enough);
}

void fishing_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *day = &g->day;
    if (ui->draw) {
        ui_panel(ui,(Rectangle){190,68,900,596});
        ui_plank(ui,(Rectangle){413,38,454,80});
        ui_text(ui,ui->art->title,"Jellyfishing",(Vector2){640,75},47,UI_CREAM);
        ui_image(ui,ui->art->ui[UI_NET],(Rectangle){392,30,87,87},WHITE,true);
        draw_jelly((Vector2){845,59},59,18,2,JELLY_PINK,1);

        Rectangle strip = {242,531,796,88};
        DrawRectangleRounded(strip,.55f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(strip,.55f,12,3,UI_AQUA);
        draw_jelly((Vector2){271,554},34,-15,2,JELLY_BLUE,1);
        draw_jelly((Vector2){309,578},33,12,1,JELLY_LILAC,1);
        draw_jelly((Vector2){986,564},49,16,1,JELLY_GOLD,1);
        caption(ui,TextFormat("5%% chance of a rare target per trip. %d%% chance to catch it.",
                              RARE_CATCH_PERCENT),640,558,616,23,UI_CREAM);
        caption(ui,"Catch it for +2 jelly. If it escapes, keep the usual haul.",640,591,616,23,UI_HONEY);
    }
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1070,87},82,NULL,(Action){ACT_CLOSE,0},true);
    if (!day_built(day,NET_LOT)) {
        store(ui);
        return;
    }
    if (day_built(day,FIELDS_LOT)) {
        if (ui->draw)
            ui_text(ui,ui->art->title,"Town trips",(Vector2){434,139},29,UI_CREAM);
        ui_bar_button(ui,UI_BLUE,(Rectangle){702,115,288,48},"Visit Jellyfish Fields",
                      (Action){ACT_FIELDS,g->fisher},true);
    } else if (ui->draw)
        ui_text(ui,ui->art->title,"Choose a leader or check a trip",(Vector2){640,139},29,UI_CREAM);
    leader_card(ui,SPONGEBOB,434);
    leader_card(ui,PATRICK,846);
    int index = day_trip(day,g->fisher);
    if (index >= 0) {
        assignment(ui,&day->trips[index]);
    } else {
        bool solo = ui_activity_available(g,g->fisher);
        offer(ui,434,false,solo);
        offer(ui,846,true,solo && ui_activity_available(g,g->fisher == SPONGEBOB ? PATRICK : SPONGEBOB));
    }
}
