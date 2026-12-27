#include "ui/widgets.h"
#include "core/level.h"

#include <math.h>

void outing_portraits(const Ui *ui, Vector2 center, float size, Color tint)
{
    for (int i = 0; i < 2; ++i) {
        Texture2D t = ui->art->people[i ? PATRICK : SPONGEBOB];
        Rectangle box = {center.x+size*(i ? -.09f : -.58f),center.y-size*.4f,size*.65f,size*.8f};
        DrawTexturePro(t,(Rectangle){0,0,t.width,t.height},box,(Vector2){0},0,tint);
    }
}

static const char *unavailable(const Game *g)
{
    const FirstDay *d = &g->day;
    if (d->outing.kind) return d->outing.ticks ? "Already out together" : "Collect reward first";
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (!(OUTING_PAIR & (1<<who))) continue;
        if (d->work[who].phase == WORK_READY) return TextFormat("Claim %s's reward",resident_names[who]);
        int trip = day_trip(d,who);
        if (trip >= 0 && !d->trips[trip].ticks) return "Collect the catch first";
        if (season_task(d,who)) return TextFormat("%s: %s",resident_names[who],season_busy(g,who));
        if (!ui_activity_available(g,who))
            return TextFormat("%s is %s",resident_names[who],enjoying_meal(g,who) ? "eating" :
                              g->receiving[who].left ? "enjoying a gift" :
                              d->visits[who] && !day_working(d,who) ? "visiting home" : "busy");
    }
    return NULL;
}

static void illustration(const Ui *ui, int kind, float x)
{
    float t = (ui->game->clock.ticks % (SIM_HZ*60))/(float)SIM_HZ;
    bool movie = kind == MOVIE_NIGHT;
    Vector2 center = {x,283};
    DrawCircleV(center,81,movie ? UI_HONEY : UI_AQUA);
    DrawCircleV(center,77,movie ? (Color){87,40,77,255} : (Color){32,34,81,255});
    if (movie) {
        for (int i = 0; i < 30; ++i) {
            float angle = 2*PI*i/30;
            Vector2 light = {x+71*cosf(angle),283+71*sinf(angle)};
            DrawCircleV(light,3,((int)(t*5)+i)%3 ? UI_HONEY : WHITE);
        }
    } else {
        DrawCircleV((Vector2){x+36,255},25,UI_CORAL);
        DrawCircleV((Vector2){x+42,248},7,(Color){206,78,56,255});
        DrawCircleV((Vector2){x+30,266},4,(Color){206,78,56,255});
        for (int i = 0; i < 13; ++i) {
            float angle = 2*PI*i/13;
            Vector2 star = {x+65*cosf(angle),283+62*sinf(angle)};
            DrawPoly(star,4,2.4f+1.4f*sinf(t*3+i),0,UI_CREAM);
        }
    }
    Rectangle box = movie ? (Rectangle){x-62,216,124,134} : (Rectangle){x-58,208+3*sinf(t*3),102,152};
    ui_image(ui,ui->art->objects[lot_kinds[outing_defs[kind].lot]],box,WHITE,true);
}

static void card(Ui *ui, int kind, float x)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const Outing *job = &d->outing;
    OutingDef def = outing_defs[kind];
    bool movie = kind == MOVIE_NIGHT, current = job->kind == kind;
    int speed = g->fast ? 20 : 1;
    if (ui->draw) {
        Rectangle card = {x-192,151,384,363};
        DrawRectangleRounded(card,.14f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(card,.14f,12,4,current ? UI_KELP : UI_BARK);
        Font f = ui->art->title;
        ui_text(ui,f,def.name,(Vector2){x,179},35,movie ? UI_HONEY : UI_AQUA);
        illustration(ui,kind,x);
        const char *description = movie ? "Mermaid Man at the Reef Cinema" : "Aboard Sandy's rocket";
        ui_text(ui,f,description,(Vector2){x,384},ui_fit(f,description,25,350),UI_CREAM);
        const char *status;
        if (!current) status = TextFormat("%s at %dx",ui_countdown(def.ticks/speed),speed);
        else if (!job->ticks) status = "Back in town!";
        else if (job->inside == OUTING_PAIR)
            status = TextFormat("%s left at %dx",ui_countdown((job->ticks+speed-1)/speed),speed);
        else if (!job->inside) status = "Walking together";
        else status = job->inside & (1<<PATRICK) ? "Waiting for SpongeBob" : "Waiting for Patrick";
        ui_text(ui,f,status,(Vector2){x,420},27,current ? UI_KELP : UI_AQUA);
        if (current && job->inside == OUTING_PAIR) {
            Rectangle bar = {x-144,441,288,6};
            DrawRectangleRounded(bar,1,8,ColorAlpha(WHITE,.28f));
            bar.width *= 1-job->ticks/(float)def.ticks;
            if (bar.width > 0) DrawRectangleRounded(bar,1,8,UI_KELP);
        }
        UiImage icons[] = {UI_COINS,UI_XP,UI_JELLY};
        int values[] = {def.reward.coins,def.reward.xp,def.reward.jelly};
        for (int i = 0; i < 3; ++i) {
            float left = x-163+i*118;
            ui_image(ui,ui->art->ui[icons[i]],(Rectangle){left,455,44,44},WHITE,true);
            ui_text(ui,f,TextFormat("+%d",values[i]),(Vector2){left+73,476},28,UI_HONEY);
        }
    }
    Rectangle button = {x-182,521,364,71};
    if (!day_built(d,def.lot)) {
        if (day_placed(d,def.lot))
            ui_bar_button(ui,UI_BLUE,button,"Find construction",(Action){ACT_FIND,lot_kinds[def.lot]},true);
        else if (day_stored(d,def.lot))
            ui_bar_button(ui,UI_BLUE,button,"Place stored rocket for free",(Action){ACT_RESTORE_DECOR,def.lot},true);
        else if (day_unlocked(d,def.lot)) {
            int cost = lot_prices[def.lot];
            const char *label = TextFormat("Place %s: %d coins",movie ? "cinema" : "rocket",cost);
            ui_bar_button(ui,UI_BLUE,button,label,(Action){ACT_LOT,def.lot},d->kitchen.coins >= cost);
        } else ui_bar_button(ui,UI_BLUE,button,"Level 5 + Bakery",(Action){ACT_BLOCK,0},false);
    } else if (current && job->ticks) {
        ui_bar_button(ui,UI_BLUE,button,movie ? "Find cinema" : "Find rocket",
                      (Action){ACT_FIND,lot_kinds[def.lot]},true);
    } else if (current) {
        bool room = day_can_credit(d,def.reward);
        ui_bar_button(ui,UI_GREEN,button,room ? "Collect team reward" : "Balance full",
                      (Action){ACT_OUTING_CLAIM,kind},room);
    } else {
        const char *reason = unavailable(g);
        ui_activity_button(ui,UI_GREEN,button,reason ? reason : movie ? "Start movie night" : "Blast off!",
                           (Action){ACT_OUTING_START,kind},!reason,(job->cooldown[kind-1]+speed-1)/speed);
    }
}

void outing_panel(Ui *ui)
{
    ui_panel(ui,(Rectangle){192,93,896,560});
    ui_plank(ui,(Rectangle){363,50,554,86});
    if (ui->draw) {
        outing_portraits(ui,(Vector2){433,91},76,WHITE);
        ui_text(ui,ui->art->title,"SpongeBob & Patrick",(Vector2){689,89},43,UI_CREAM);
        ui_text(ui,ui->art->title,"Includes a teamwork bonus of 20 coins, 5 XP and 1 jelly",
                (Vector2){640,609},22,UI_CREAM);
    }
    card(ui,MOVIE_NIGHT,436);
    card(ui,MARS_TRIP,844);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1062,105},78,NULL,(Action){ACT_CLOSE,0},true);
}
