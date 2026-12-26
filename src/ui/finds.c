#include "ui/widgets.h"
#include "core/level.h"

#include <limits.h>
#include <math.h>

static void glint(Vector2 p, float r, Color color)
{
    DrawEllipseV(p,r*.24f,r,color);
    DrawEllipseV(p,r*.77f,r*.26f,color);
}

void finds_map(Ui *ui)
{
    const Game *g = ui->game;
    if (!g->day.finds.seed || g->drag_food >= 0 || g->tool != BROWSE || !ui->live) return;
    for (int i = 0; i < FIND_COUNT; ++i) {
        if (!g->day.finds.item[i].tile) continue;
        Rectangle box = ground_find_box(g,i);
        Vector2 p = {box.x+box.width*.5f,box.y+box.height*.5f};
        if (!ui_hover_circle(ui,p,fmaxf(14,box.width*.46f))) continue;
        ui->act = (Action){ACT_CLAIM_FIND,i};
        if (ui->draw) {
            Rectangle view = view_bounds();
            const char *label = i == FIND_WOOD ? "Pick up driftwood" : "Open treasure";
            float margin = ui_measure(ui->art->title,label,24).x/2+6;
            float x = fminf(VIEW_W-view.x-margin,fmaxf(view.x+margin,p.x));
            float y = box.y < view.y+40 ? box.y+box.height+20 : box.y-20;
            ui_text(ui,ui->art->title,label,(Vector2){x,y},24,UI_CREAM);
        }
    }
}

void finds_button(Ui *ui)
{
    const Game *g = ui->game;
    if (!g->day.wishes[DAVE].served || g->drag_food >= 0) return;
    int count = 0;
    for (int i = 0; i < FIND_COUNT; ++i) count += g->day.finds.item[i].tile != 0;
    Rectangle view = view_bounds();
    Vector2 p = {809-view.x,635-view.y};
    bool hot = ui_icon_button(ui,UI_ROUND,GLYPH_NONE,p,96,"Finds",(Action){ACT_FINDS,0},true);
    if (!ui->draw) return;
    float r = hot ? 31 : 28;
    ui_image(ui,ui->art->ui[UI_TREASURE],(Rectangle){p.x-r,p.y-r,2*r,2*r},WHITE,true);
    if (count) {
        Vector2 badge = {p.x+32,p.y-31};
        DrawCircleV(badge,17,UI_BARK);
        DrawCircleV(badge,15,RED);
        ui_text(ui,ui->art->title,TextFormat("%d",count),badge,23,WHITE);
    }
}

static void find_card(Ui *ui, int kind, float y)
{
    const FirstDay *d = &ui->game->day;
    GroundFind item = d->finds.item[kind];
    bool wood = kind == FIND_WOOD;
    float cy = y+84;
    if (ui->draw) {
        Font f = ui->art->title;
        Rectangle card = {253,y,774,168};
        Color color = wood ? UI_AQUA : UI_HONEY;
        DrawRectangleRounded(card,.22f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(card,.22f,12,3,UI_BARK);
        DrawCircleV((Vector2){343,cy},67,color);
        DrawCircleV((Vector2){343,cy},62,(Color){27,90,116,255});
        ui_image(ui,ui->art->ui[wood ? UI_DRIFTWOOD : UI_TREASURE],
                 (Rectangle){290,cy-53,106,106},WHITE,true);
        glint((Vector2){389,cy-39},12,WHITE);
        glint((Vector2){293,cy+23},8,color);
        const char *name = !wood ? "Treasure chest" : !d->finds.driftwood ? "First driftwood" : "Loose driftwood";
        ui_text(ui,f,name,(Vector2){575,cy-44},34,color);
        const char *hint = wood ? TextFormat("In the Pantry: %d",d->finds.driftwood) : "One chest at a time";
        ui_text(ui,f,hint,(Vector2){575,cy+46},22,UI_CREAM);
        if (item.tile) {
            const char *reward = wood ? TextFormat("+%d driftwood",item.amount) :
                                 item.amount ? TextFormat("+%d XP   +%d jelly",item.xp,item.amount) :
                                               TextFormat("+%d XP",item.xp);
            ui_text(ui,f,reward,(Vector2){575,cy},29,UI_KELP);
        } else {
            const char *label = !wood ? "XP and a chance of jelly" :
                                d->finds.driftwood ? "1 to 5 pieces" : "4 pieces";
            ui_text(ui,f,label,(Vector2){575,cy},24,UI_CREAM);
            bool full = item.ticks <= 5*SIM_HZ && !city_finds_room(ui->game->city,d,&ui->game->town);
            ui_text(ui,f,full ? "Need open sand" : "Next search in",(Vector2){862,cy-24},24,
                    full ? UI_CORAL : UI_CREAM);
            ui_text(ui,f,ui_countdown(item.ticks),(Vector2){862,cy+18},38,color);
        }
    }
    if (!item.tile) return;
    bool room = wood ? d->finds.driftwood <= INT_MAX-item.amount :
                       day_can_credit(d,(Payout){0,item.xp,item.amount});
    ui_bar_button(ui,UI_BLUE,(Rectangle){743,y+15,238,62},"Locate",(Action){ACT_LOCATE_FIND,kind},true);
    ui_bar_button(ui,UI_GREEN,(Rectangle){743,y+87,238,66},room ? "Collect" : "Full",
                  (Action){ACT_CLAIM_FIND,kind},room);
}

void finds_panel(Ui *ui)
{
    ui_panel(ui,(Rectangle){201,113,878,503});
    ui_plank(ui,(Rectangle){429,72,422,88});
    if (ui->draw) {
        ui_text(ui,ui->art->title,"Town finds",(Vector2){640,113},44,UI_CREAM);
        ui_text(ui,ui->art->title,"Check beside buildings for treasure. Searches run at 1x during play.",
                (Vector2){640,565},23,UI_CREAM);
    }
    find_card(ui,FIND_CHEST,179);
    find_card(ui,FIND_WOOD,364);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1050,128},80,NULL,(Action){ACT_CLOSE,0},true);
}
