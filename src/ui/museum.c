#include "ui/widgets.h"
#include "core/level.h"

#include <math.h>

static void label(Ui *ui, const char *text, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui->art->title;
    ui_text(ui,f,text,(Vector2){x,y},ui_fit(f,text,size,width),ink);
}

static void card(Ui *ui, Rectangle box)
{
    if (!ui->draw) return;
    DrawRectangleRounded(box,.14f,12,UI_SEA);
    DrawRectangleRoundedLinesEx(box,.14f,12,4,UI_BARK);
}

static void frame(Ui *ui, const char *title)
{
    ui_panel(ui,(Rectangle){116,80,1048,576});
    ui_plank(ui,(Rectangle){343,42,594,84});
    label(ui,title,640,81,538,44,UI_CREAM);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1140,99},78,NULL,(Action){ACT_CLOSE,0},true);
}

static const char *busy(const Game *g, int who)
{
    const FirstDay *d = &g->day;
    int trip = day_trip(d,who);
    if (d->work[who].phase == WORK_READY)
        return who == JUDY ? "Collect Judy's bun reward first" : "Collect the Jellyfish Dance reward first";
    if (day_job(d,who).phase == WORK_READY) return TextFormat("Collect %s's reward first",resident_names[who]);
    if (trip >= 0 && !d->trips[trip].ticks) return "Collect the catch first";
    if (season_busy(g,who)) return TextFormat("%s: %s",resident_names[who],season_busy(g,who));
    const char *reason = "busy";
    if (g->meals[who].left) reason = "eating";
    else if (g->receiving[who].left) reason = "enjoying a gift";
    else if (g->celebration_left[who]) reason = "celebrating";
    else if (school_busy(d,who)) reason = "with Mrs. Puff";
    else if (lagoon_busy(d,who)) reason = "at Goo Lagoon";
    else if (tiki_busy(d,who)) reason = "at Ticki Tacka";
    else if (trip >= 0) reason = "jellyfishing";
    else if (outing_busy(d,who)) reason = "out with Patrick";
    else if (who == SPONGEBOB && d->leash.ticks) reason = "out on a walk";
    else if (who == SPONGEBOB && day_sparring(d)) reason = "practicing karate";
    else if (d->work[who].phase) reason = who == JUDY ? "sniffing fresh buns" : "dancing";
    else if (d->visits[who]) reason = "visiting home";
    return TextFormat("%s is %s",resident_names[who],reason);
}

static void tour(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    IndoorJob job = d->work[JUDY];
    bool ready = judy_returned(g);
    bool available = day_present(d,JUDY) && !job.phase && ui_activity_available(g,JUDY);
    card(ui,(Rectangle){609,148,504,225});
    if (ui->draw) {
        ui_image(ui,ui->art->people[JUDY],(Rectangle){627,173,104,161},WHITE,true);
        label(ui,"Judy's museum visit",908,183,376,33,UI_HONEY);
        const char *hint = !day_present(d,JUDY) ? "Welcome Judy in Build > Places > Homes" :
                           !d->museum_visit ? (available ? "Admire the golden spatula" : busy(g,JUDY)) :
                           ready ? "Back from the museum!" : job.phase == WORK_GOING ? "Walking to the museum" :
                           job.phase == WORK_READY ? "Leaving the museum" : "Admiring the exhibits";
        label(ui,hint,908,221,377,24,UI_CREAM);
        Payout reward = museum_reward();
        int left = d->museum_visit && job.phase != WORK_GOING ? job.ticks : MUSEUM_TICKS;
        label(ui,TextFormat("%s   +%d coins   +%d XP",ui_countdown(ui_job_eta(g,left)),reward.coins,reward.xp),
              909,262,353,25,UI_AQUA);
    }
    Rectangle button = {740,293,340,58};
    if (ready) {
        bool room = day_can_credit(d,museum_reward());
        ui_bar_button(ui,UI_GREEN,button,room ? "Collect reward" : "Balance full",
                      (Action){ACT_MUSEUM_CLAIM,JUDY},room);
    } else if (d->museum_visit)
        ui_bar_button(ui,UI_BLUE,button,"View on map",(Action){ACT_FIND,MUSEUM},true);
    else if (!day_present(d,JUDY))
        ui_bar_button(ui,UI_BLUE,button,"Open Homes",(Action){ACT_BUILD,0},true);
    else ui_activity_button(ui,UI_GREEN,button,"Send Judy",(Action){ACT_VISIT_MUSEUM,JUDY},
                            available,ui_job_eta(g,d->museum_cooldown));
}

void museum_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    bool moved = day_present(d,NEPTUNE), ready = day_neptune_ready(d);
    frame(ui,"Fry Cook Museum");
    card(ui,(Rectangle){165,148,421,454});
    if (ui->draw) {
        label(ui,moved ? "King Neptune's home" : "A royal invitation",375,187,380,34,UI_HONEY);
        ui_image(ui,ui->art->objects[MUSEUM],(Rectangle){195,218,263,225},WHITE,true);
        ui_image(ui,ui->art->people[NEPTUNE],(Rectangle){399,209,152,242},WHITE,true);
        label(ui,moved ? "Rent: 80 coins + 12 XP every 3 hours" :
              ready ? "Your Krabby Patty caught his eye!" : "Collect a Krabby Patty at the grill.",
              375,474,393,24,UI_CREAM);
        if (moved) {
            int rent = day_rent_left(d,NEPTUNE);
            label(ui,rent ? TextFormat("Rent in %s at %dx",ui_countdown(ui_job_eta(g,rent)),g->fast ? 20 : 1) : "Rent ready!",
                  375,509,355,24,UI_AQUA);
        } else label(ui,"King Neptune   +1 resident   +10 XP",375,507,379,23,UI_AQUA);
    }
    Rectangle button = {197,530,355,57};
    if (moved && !day_rent_left(d,NEPTUNE)) {
        bool room = day_can_credit(d,(Payout){80,12,0});
        ui_bar_button(ui,UI_GREEN,button,room ? "Collect rent" : "Balance full",(Action){ACT_RENT,MUSEUM_LOT},room);
    } else if (contest_member(d,SPONGEBOB))
        ui_bar_button(ui,UI_BLUE,button,"Watch contest",(Action){ACT_COOKOFF,NEPTUNE},true);
    else if (moved)
        ui_bar_button(ui,UI_BLUE,button,"Find Neptune",(Action){ACT_RESIDENT,NEPTUNE},
                      resident_available(g,NEPTUNE) || lagoon_busy(d,NEPTUNE));
    else if (ready)
        ui_bar_button(ui,UI_GREEN,button,"Welcome Neptune",(Action){ACT_WELCOME_NEPTUNE,0},
                      day_can_credit(d,(Payout){0,10,0}));
    else ui_bar_button(ui,UI_BLUE,button,"Find Krusty Krab",(Action){ACT_FIND,KRUSTY_KRAB},true);
    tour(ui);
    card(ui,(Rectangle){609,389,504,129});
    ui_image(ui,ui->art->food[BURGER],(Rectangle){635,407,97,93},WHITE,true);
    label(ui,moved ? "SpongeBob vs. King Neptune" : "Welcome Neptune to compete",910,422,372,26,UI_CREAM);
    ui_bar_button(ui,UI_GREEN,(Rectangle){741,446,340,56},"Grill contest",(Action){ACT_COOKOFF,NEPTUNE},moved);
    ui_bar_button(ui,UI_BLUE,(Rectangle){611,536,500,67},"Mrs. Puff's field trips",
                  (Action){ACT_SCHOOL_PANEL,FIELD_TRIP},true);
}

static void chef(Ui *ui, int who, float x)
{
    const Game *g = ui->game;
    const Art *art = ui->art;
    bool king = who == NEPTUNE;
    int slot = king ? CHEF_KING : CHEF_SPONGE;
    float h = king ? 164 : 128, f = chef_frame(g,who);
    Rectangle body = {x-70,419-h,140,h};
    if (!art->cast) {
        ui_image(ui,art->people[who],body,WHITE,true);
        return;
    }
    draw_actor(art,slot,body,king,WHITE);
    Vector2 grip = actor_anchor(art,slot,body,king);
    float side = king ? -1 : 1;
    float flip = fmaxf(0,1-fabsf(f-18)/6);
    Vector2 blade = {x+side*94,363-25*flip};
    DrawLineEx(grip,blade,8,UI_INK);
    DrawLineEx(grip,blade,4,UI_AQUA);
    DrawRectangleRounded((Rectangle){blade.x-23,blade.y-10,46,16},.45f,8,UI_INK);
    DrawRectangleRounded((Rectangle){blade.x-22,blade.y-8,44,12},.4f,8,(Color){191,218,229,255});
    for (int i = -1; i <= 1; ++i) DrawRectangle(blade.x+9*i-2,blade.y-6,4,8,UI_SEA);
    float t = fmaxf(0,fminf(1,(f-16)/26));
    Texture2D patty = art->food[PATTY];
    float arc = 4*t*(1-t);
    float height = 21+26*fabsf(sinf(PI*t));
    DrawTexturePro(patty,(Rectangle){0,0,patty.width,patty.height},
                   (Rectangle){blade.x+side*32*arc,blade.y-16-100*arc,55,height},
                   (Vector2){27.5f,height/2},side*t*360,WHITE);
}

static void show_grill(Ui *ui)
{
    card(ui,(Rectangle){166,144,947,330});
    if (!ui->draw) return;
    label(ui,"SpongeBob",371,181,292,33,UI_HONEY);
    label(ui,"King Neptune",913,181,294,33,UI_HONEY);
    label(ui,"VS",640,182,98,43,UI_CORAL);
    ui_image(ui,ui->art->objects[KRUSTY_KRAB],(Rectangle){526,212,228,162},WHITE,true);
    DrawEllipse(640,427,380,30,(Color){6,33,58,200});
    chef(ui,SPONGEBOB,357);
    chef(ui,NEPTUNE,922);
    Rectangle grill = {399,370,482,66};
    DrawRectangleRounded(grill,.26f,8,UI_INK);
    DrawRectangleRounded((Rectangle){404,374,472,55},.24f,8,(Color){105,142,163,255});
    DrawRectangleRounded((Rectangle){407,377,466,20},.45f,8,(Color){47,42,60,255});
    for (int i = 0; i < 22; ++i)
        DrawLineEx((Vector2){422+i*21,380},(Vector2){417+i*21,394},4,UI_TEAK);
    for (int i = 0; i < 4; ++i) {
        DrawCircle(436+136*i,414,11,UI_INK);
        DrawCircle(436+136*i,413,8,UI_CORAL);
    }
    for (int i = 0; i < CONTEST_PATTIES; ++i)
        ui_image(ui,ui->art->food[BURGER],(Rectangle){534+i*74,330,66,66},WHITE,true);
    label(ui,"The regular grill keeps cooking during the contest.",640,451,863,23,UI_AQUA);
}

void cookoff_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    IndoorJob king = d->work[NEPTUNE], cook = d->work[SPONGEBOB];
    frame(ui,"Grill contest");
    show_grill(ui);
    bool ready = king.phase == WORK_READY;
    bool inside = king.phase == WORK_INSIDE && cook.phase == WORK_INSIDE;
    bool sponge_free = !day_job(d,SPONGEBOB).phase && ui_activity_available(g,SPONGEBOB);
    bool available = sponge_free && ui_activity_available(g,NEPTUNE);
    bool space = city_contest_room(g->city,d);
    bool room = space && day_can_credit(d,work_reward(NEPTUNE));
    if (ui->draw) {
        const char *status = ready ? room ? "Both chefs are done!" : !space ?
                             "Make room for 3 Krabby Patties" : "Balance full" :
                             inside ? TextFormat("Cooking!   %s left",ui_countdown(ui_job_eta(g,king.ticks))) :
                             king.phase ? king.phase == WORK_INSIDE ? "Waiting for SpongeBob" :
                             cook.phase == WORK_INSIDE ? "Waiting for Neptune" : "Walking to the Krusty Krab" :
                             available ? TextFormat("Meet at the Krusty Krab   %s at %dx",
                                         ui_countdown(ui_job_eta(g,GRILL_CONTEST_TICKS)),g->fast ? 20 : 1) :
                             busy(g,sponge_free ? NEPTUNE : SPONGEBOB);
        label(ui,status,640,503,910,31,UI_CREAM);
        label(ui,TextFormat("%d Krabby Patties + %d XP   (includes a team bonus of 1 patty + 5 XP)",
                            CONTEST_PATTIES,work_reward(NEPTUNE).xp),640,539,943,25,UI_HONEY);
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){187,565,267,59},"Museum",(Action){ACT_MUSEUM,NEPTUNE},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){461,565,288,59},"Find Krusty Krab",(Action){ACT_FIND,KRUSTY_KRAB},true);
    Rectangle button = {755,565,343,59};
    if (ready && !space)
        ui_bar_button(ui,UI_BLUE,button,"Pantry",(Action){ACT_PANTRY,0},true);
    else if (ready)
        ui_bar_button(ui,UI_GREEN,button,room ? "Collect prize" : "Balance full",
                      (Action){ACT_COOKOFF_CLAIM,NEPTUNE},room);
    else if (king.phase)
        ui_bar_button(ui,UI_GREEN,button,g->event_return == NO_PANEL ? "Back to town" : "Back",
                      (Action){ACT_CLOSE,0},true);
    else ui_activity_button(ui,UI_GREEN,button,"Start contest",(Action){ACT_COOKOFF_START,0},
                            available,ui_job_eta(g,d->cooldown[NEPTUNE]));
}
