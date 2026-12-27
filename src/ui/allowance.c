#include "ui/widgets.h"
#include "core/level.h"

#include <math.h>

static const char *const conversation[ALLOWANCE_LINES][2] = {
    {"Daddy, can we double", "my weekly allowance?"},
    {"Aye! I'll pay ye twice", "as often. Half as much."},
    {"Hey! How about a raise", "if I help close up?"},
    {"Throw in counting the till", "and ye've got a deal!"}
};

static void line(const Ui *ui, const char *text, float x, float y, float width, float size, Color ink)
{
    Font f = ui->art->title;
    ui_text(ui,f,text,(Vector2){x,y},ui_fit(f,text,size,width),ink);
}

// The five signal flags from the restaurant's awning.
static void flags(void)
{
    Color blue = {41,84,171,255}, red = {213,52,57,255}, yellow = {255,216,64,255};
    Vector2 last = {421,149};
    for (int i = -2; i <= 2; ++i) {
        int x = 640+71*i, y = 155-i*i;
        Vector2 tie = {x,y};
        DrawLineEx(last,tie,4,UI_BARK);
        last = tie;
        DrawRectangle(x-21,y-1,42,26,UI_SEA);
        DrawRectangle(x-19,y+1,38,21,i == -2 || i == 1 ? red : i ? yellow : blue);
        if (i == -2 || i == 1) {
            Color stripe = i == 1 ? WHITE : yellow;
            DrawRectangle(x-19,y+9,38,5,stripe);
            DrawRectangle(x-3,y+1,6,21,stripe);
        } else if (i == -1) DrawCircle(x,y+11,8,blue);
        else if (!i) DrawTriangle((Vector2){x-19,y+1},(Vector2){x+19,y+22},(Vector2){x+19,y+1},WHITE);
        else DrawRectangle(x,y+1,19,21,blue);
    }
    DrawLineEx(last,(Vector2){859,149},4,UI_BARK);
}

static void dining_room(const Ui *ui)
{
    const Game *g = ui->game;
    float time = (g->clock.ticks % (SIM_HZ*60)+g->clock.remainder)/SIM_HZ;
    Rectangle stage = {165,144,950,268};
    DrawRectangleRounded(stage,.14f,12,(Color){31,75,77,255});
    DrawRectangleGradientV(175,148,930,159,(Color){37,131,164,255},(Color){112,208,198,255});
    for (int i = 0; i < 13; ++i) {
        float u = fmodf(i*.31f+time*(4+i%3)/60,1);
        Vector2 p = {194+((i*149)%891)+5*sinf(9*u+i),291-132*u};
        float r = 4+i%5;
        DrawRing(p,r-1.6f,r,0,360,20,ColorAlpha(WHITE,.33f*sinf(PI*u)));
    }
    // Sea light behind the diamond panes, timber sill and green floorboards.
    for (int i = 0; i < 6; ++i) {
        int x = 175+155*i;
        Color rail = {31,91,117,129};
        DrawLineEx((Vector2){x,149},(Vector2){x+155,303},5,rail);
        DrawLineEx((Vector2){x,303},(Vector2){x+155,149},5,rail);
        DrawLineEx((Vector2){x+93,149},(Vector2){x+7,301},15,(Color){207,255,255,35});
        DrawLineEx((Vector2){x+110,149},(Vector2){x+24,301},5,(Color){207,255,255,40});
    }
    const int posts[] = {177,421,859,1103};
    for (int i = 0; i < 4; ++i) {
        int x = posts[i];
        DrawRectangle(x-10,155,20,152,UI_BARK);
        DrawRectangle(x-7,150,13,155,(Color){159,86,47,255});
        DrawRectangle(x-5,150,3,155,(Color){220,142,72,255});
    }
    DrawRectangle(166,293,948,26,UI_BARK);
    DrawRectangle(166,296,948,16,(Color){169,96,55,255});
    DrawRectangle(166,296,948,4,(Color){246,178,97,255});
    DrawRectangleGradientV(166,317,948,83,(Color){69,144,124,255},(Color){32,77,78,255});
    for (int i = -6; i <= 6; ++i)
        DrawLineEx((Vector2){640+60*i,317},(Vector2){640+78*i,401},3,(Color){19,66,71,150});
    DrawRectangle(167,345,946,2,(Color){22,71,76,140});
    DrawRectangle(167,389,946,2,(Color){22,71,76,140});
    flags();
    DrawRectangleRoundedLinesEx(stage,.14f,12,5,UI_BARK);
}

static void boat(int current)
{
    DrawEllipse(640,384,252,16,(Color){7,36,49,115});
    DrawRectangleRounded((Rectangle){391,320,498,69},1,20,UI_SEA);
    DrawRectangleRounded((Rectangle){395,321,490,64},1,20,(Color){183,47,48,255});
    DrawRectangleRounded((Rectangle){382,308,516,60},1,20,UI_SEA);
    DrawRectangleRounded((Rectangle){386,310,508,54},1,20,(Color){178,206,212,255});
    DrawRectangleRounded((Rectangle){386,310,508,48},1,20,(Color){238,244,234,255});
    DrawRectangleRounded((Rectangle){376,309,528,14},1,10,UI_BARK);
    DrawRectangleRounded((Rectangle){379,311,522,8},1,10,(Color){237,167,84,255});
    DrawRectangle(386,311,508,3,UI_PARCH);
    for (int side = -1; side <= 1; side += 2) {
        int x = 640+side*196;
        DrawCircle(x,345,17,UI_SEA);
        DrawCircle(x,345,14,UI_HONEY);
        DrawCircle(x,345,10,UI_SEA);
        DrawCircle(x-3,342,3,UI_AQUA);
        for (int j = 0; j < 4; ++j)
            DrawCircle(x+(j%2 ? 9 : -9),345+(j/2 ? 9 : -9),1.2f,UI_TEAK);
    }
    for (int i = 0; i < ALLOWANCE_LINES; ++i) {
        DrawCircle(607+22*i,333,i == current ? 7 : 5,UI_SEA);
        DrawCircle(607+22*i,333,i == current ? 5 : 3,i == current ? UI_HONEY : UI_AQUA);
    }
}

static float slide(float f, float start, float end)
{
    float u = fminf(1,fmaxf(0,(f-start)/(end-start)));
    return u*u*(3-2*u);
}

static void till(const Ui *ui, int i, float f)
{
    // "Half as much": one of the two coins rolls back into the register.
    // His final tap opens the drawer and sends it back to Pearl.
    float tap = f-ALLOWANCE_TILL_OPEN;
    float back = i == 0 ? 0 : i == 1 ? slide(f,46,65) : i == 2 ? 1 : 1-slide(tap,0,25);
    float drawer = i == 1 ? slide(f,47,52)-slide(f,63,70) :
                   i == 3 ? slide(tap,-1,4)-slide(tap,10,19) : 0;
    for (int n = 0; n < 2; ++n) {
        float x = n ? 451+392*back : 416;
        DrawEllipse((int)x,311,16,3,(Color){28,41,38,160});
        Texture2D coin = ui->art->ui[UI_COINS];
        DrawTexturePro(coin,(Rectangle){0,0,coin.width,coin.height},(Rectangle){x,295,33,33},
                       (Vector2){16.5f,16.5f},n ? 1080*back : 0,WHITE);
    }
    Color metal = {137,176,193,255};
    DrawRectangleRounded((Rectangle){819,278,49,34},.35f,8,UI_SEA);
    DrawRectangleRounded((Rectangle){822,281,43,27},.3f,8,metal);
    DrawRectangle(826,284,34,12,UI_SEA);
    for (int j = 0; j < 3; ++j) DrawRectangle(830+10*j,287,6,6,i == 3 && tap >= 0 ? UI_KELP : UI_HONEY);
    DrawRectangleRounded((Rectangle){816-32*drawer,299,61,13},.3f,6,UI_SEA);
    DrawRectangle(819-32*drawer,302,49,7,metal);
    DrawRectangleRounded((Rectangle){809,295,76,17},.4f,8,UI_SEA);
    DrawRectangle(812,298,70,11,metal);
    for (int j = 0; j < 6; ++j) DrawRectangle(816+11*j,300,8,6,j == 5 ? UI_CORAL : UI_CREAM);
    if (i == 3 && tap > 23 && tap < 40) {
        float light = sinf((tap-23)*PI/17);
        for (int j = -1; j <= 1; ++j) {
            Vector2 ray = {cosf(.7f*j),sinf(.7f*j)};
            DrawLineEx((Vector2){451+19*ray.x,295+19*ray.y},
                       (Vector2){451+(19+14*light)*ray.x,295+(19+14*light)*ray.y},3*light,UI_PARCH);
        }
    }
}

static void speaker(const Ui *ui, int who, int x, bool talking)
{
    bool pearl = who == PEARL;
    float h = pearl ? 201 : 181;
    DrawEllipse(x,363,pearl ? 48 : 65,10,(Color){7,36,49,135});
    Rectangle body = {x-h/2,363-h,h,h};
    if (ui->art->cast)
        draw_actor(ui->art,pearl ? ALLOWANCE_PEARL : ALLOWANCE_KRABS,body,!pearl,WHITE);
    else ui_image(ui,ui->art->people[who],body,WHITE,false);
    line(ui,resident_names[who],x,389,175,29,talking ? UI_HONEY : UI_CREAM);
}

static void scene(const Ui *ui)
{
    const Game *g = ui->game;
    int i = g->allowance_line;
    bool pearl = !(i%2);
    dining_room(ui);
    boat(i);
    till(ui,i,allowance_frame(g));
    speaker(ui,PEARL,296,pearl);
    speaker(ui,KRABS,979,!pearl);

    Rectangle bubble = {426,185,428,88};
    float side = pearl ? -1 : 1, x = 640+side*211;
    DrawRectangleRounded((Rectangle){423,182,434,94},.58f,14,UI_SEA);
    DrawTriangle((Vector2){x,220-18*side},(Vector2){x,220+18*side},
                 (Vector2){x+29*side,252},UI_SEA);
    DrawRectangleRounded(bubble,.56f,14,UI_CREAM);
    DrawTriangle((Vector2){x,220-14*side},(Vector2){x,220+14*side},
                 (Vector2){x+21*side,244},UI_CREAM);
    Font font = ui->art->body;
    float size = ui_fit(font,conversation[i][0],34,393);
    size = ui_fit(font,conversation[i][1],size,393);
    for (int j = 0; j < 2; ++j) {
        const char *text = conversation[i][j];
        Vector2 m = ui_measure(font,text,size);
        DrawTextEx(font,text,(Vector2){640-m.x/2,210+37*j-m.y/2},size,.02f*size,UI_SEA);
    }
}

static const char *busy(const Game *g, int who)
{
    if (lagoon_busy(&g->day,who)) return TextFormat("%s is at Goo Lagoon.",resident_names[who]);
    if (ride_busy(&g->day,who)) return TextFormat("%s is on a ride.",resident_names[who]);
    if (g->day.visits[who]) return "Pearl is visiting the Anchor House.";
    if (who == KRABS && g->day.work[who].phase == WORK_READY) return "Collect the Count money reward first.";
    if (who == KRABS && day_working(&g->day,KRABS)) return "Mr. Krabs is counting money.";
    if (reacting(g,who)) return TextFormat("%s is finishing a meal.",resident_names[who]);
    return TextFormat("%s is busy. Try again in a moment.",resident_names[who]);
}

void allowance_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    IndoorJob pearl = d->work[PEARL], krabs = d->work[KRABS];
    bool ready = pearl.phase == WORK_READY;
    bool together = pearl.phase == WORK_INSIDE && krabs.phase == WORK_INSIDE;
    bool available = allowance_available(g,PEARL) && allowance_available(g,KRABS);
    Payout reward = work_reward(PEARL);
    int speed = g->fast ? 20 : 1;
    ui_panel(ui,(Rectangle){116,80,1048,576});
    ui_plank(ui,(Rectangle){343,42,594,84});
    if (ui->draw) {
        line(ui,"Weekly allowance",640,81,538,44,UI_CREAM);
        scene(ui);
        const char *status = ready ? "Deal! Collect the shared reward." :
            together ? TextFormat("Negotiating at the Krusty Krab   /   %s left",
                                  ui_countdown((pearl.ticks+speed-1)/speed)) :
            pearl.phase == WORK_INSIDE ? "Pearl is waiting for Mr. Krabs." :
            pearl.phase && krabs.phase == WORK_INSIDE ? "Mr. Krabs is waiting for Pearl." :
            pearl.phase ? "Walking to the Krusty Krab..." :
            d->cooldown[PEARL] ? "Allowance collected! Give Mr. Krabs a moment to recover." :
            !available ? busy(g,allowance_available(g,PEARL) ? KRABS : PEARL) :
            TextFormat("Meet at the Krusty Krab   /   %s at %dx",ui_countdown(ALLOWANCE_TICKS/speed),speed);
        line(ui,status,640,439,896,31,ready ? UI_KELP : UI_CREAM);
        DrawRectangleRounded((Rectangle){183,465,914,83},.32f,10,UI_PARCH);
        ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){209,480,53,53},WHITE,true);
        line(ui,TextFormat("+%d",reward.coins),319,506,105,36,UI_CREAM);
        ui_image(ui,ui->art->ui[UI_XP],(Rectangle){390,480,53,53},WHITE,true);
        line(ui,TextFormat("+%d",reward.xp),483,506,86,36,UI_CREAM);
        Font f = ui->art->body;
        ui_text_left(ui,f,"Each earns 65 coins and 14 XP",(Vector2){562,475},26,UI_BARK);
        ui_text_left(ui,f,"Team bonus: 10 coins and 2 XP",(Vector2){562,509},24,UI_SEA);
    }
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1140,99},78,NULL,(Action){ACT_CLOSE,0},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){520,341,240,56},
                  g->allowance_line+1 == ALLOWANCE_LINES ? "Read again" : "Next line",
                  (Action){ACT_ALLOWANCE_LINE,0},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){180,565,348,63},"Find Krusty Krab",(Action){ACT_FIND,KRUSTY_KRAB},true);
    ui_bar_button(ui,UI_PLANK,(Rectangle){544,565,187,63},g->fast ? "Speed 20x" : "Speed 1x",
                  (Action){ACT_SPEED,0},true);
    Rectangle action = {750,565,350,63};
    if (ready) {
        bool room = day_can_credit(d,reward);
        ui_bar_button(ui,UI_GREEN,action,room ? "Collect reward" : "Balance full",
                      (Action){ACT_ALLOWANCE_CLAIM,PEARL},room);
    } else if (pearl.phase)
        ui_bar_button(ui,UI_GREEN,action,"Back",(Action){ACT_CLOSE,0},true);
    else ui_activity_button(ui,UI_GREEN,action,"Start talks",(Action){ACT_ALLOWANCE_START,PEARL},
                            available,(d->cooldown[PEARL]+speed-1)/speed);
}
