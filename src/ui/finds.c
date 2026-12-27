#include "ui/widgets.h"
#include "core/level.h"
#include "core/drops.h"
#include "render/flyby.h"

#include <limits.h>
#include <math.h>

static void glint(Vector2 p, float r, Color color)
{
    DrawEllipseV(p,r*.24f,r,color);
    DrawEllipseV(p,r*.77f,r*.26f,color);
}

static void hint(Ui *ui, Rectangle box, const char *label)
{
    Rectangle view = view_bounds();
    float margin = ui_measure(ui->art->title,label,24).x/2+6;
    float x = fminf(VIEW_W-view.x-margin,fmaxf(view.x+margin,box.x+box.width*.5f));
    float y = box.y < view.y+40 ? box.y+box.height+20 : box.y-20;
    ui_text(ui,ui->art->title,label,(Vector2){x,y},24,UI_CREAM);
}

void finds_map(Ui *ui)
{
    const Game *g = ui->game;
    if (g->drag_food >= 0 || g->tool != BROWSE || !ui->live) return;
    // Same press, drag and release as a chest. The negative id is stable
    // across relocation, other collections and reuse of a vacant slot.
    for (int i = DROP_LIMIT-1; i >= 0; --i) {
        Rectangle b = drop_box(g,i);
        Vector2 p = {b.x+b.width/2,b.y+b.height/2};
        if (!b.width || !ui_hover_circle(ui,p,b.width/2)) continue;
        StreetDrop a = g->day.drops[i];
        ui->act = (Action){ACT_CLAIM_FIND,-a.id};
        if (ui->draw) hint(ui,b,drop_name(a.item));
        return;
    }
    for (int i = 0; i < FIND_COUNT; ++i) {
        if (!g->day.finds.item[i].tile) continue;
        Rectangle box = ground_find_box(g,i);
        Vector2 p = {box.x+box.width*.5f,box.y+box.height*.5f};
        if (!ui_hover_circle(ui,p,fmaxf(14,box.width*.46f))) continue;
        ui->act = (Action){ACT_CLAIM_FIND,i};
        if (ui->draw) hint(ui,box,i == FIND_WOOD ? "Pick up driftwood" : "Open treasure");
    }
}

void finds_button(Ui *ui)
{
    const Game *g = ui->game;
    int count = drop_count(&g->day);
    if ((!g->day.wishes[DAVE].served && !count) || g->drag_food >= 0) return;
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
    const FirstDay *d = &ui->game->day;
    int n = drop_count(d);
    ui_panel(ui,(Rectangle){201,113,878,n ? 551 : 503});
    ui_plank(ui,(Rectangle){429,72,422,88});
    if (ui->draw) {
        ui_text(ui,ui->art->title,"Town finds",(Vector2){640,113},44,UI_CREAM);
        if (!n) ui_text(ui,ui->art->title,"Check beside buildings for treasure. Searches run at 1x during play.",
                        (Vector2){640,565},23,UI_CREAM);
    }
    find_card(ui,FIND_CHEST,179);
    find_card(ui,FIND_WOOD,364);
    int column = 0;
    for (int i = 0; i < DROP_LIMIT; ++i) {
        StreetDrop a = d->drops[i];
        if (!a.id) continue;
        float x = 640+266*(column++-(n-1)*.5f);
        if (ui->draw) {
            const char *name = drop_name(a.item);
            float w = ui_measure(ui->art->title,name,23).x;
            ui_image(ui,drop_icon(ui->art,a.item),(Rectangle){x-117,542,40,40},WHITE,true);
            ui_text(ui,ui->art->title,name,(Vector2){x+20,562},23*fminf(1,182/w),UI_CREAM);
        }
        ui_bar_button(ui,UI_BLUE,(Rectangle){x-125,585,112,50},"Locate",(Action){ACT_LOCATE_FIND,-a.id},!a.stored);
        ui_bar_button(ui,UI_GREEN,(Rectangle){x-8,585,133,50},TextFormat("Collect %d",i+1),
                      (Action){ACT_CLAIM_FIND,-a.id},true);
    }
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1050,128},80,NULL,(Action){ACT_CLOSE,0},true);
}
