#include "ui/widgets.h"
#include "render/scenery.h"

#include <math.h>

static void twinkle(Vector2 p, float r, Color ink)
{
    for (int i = 0; i < 4; ++i) {
        float a = i*PI/4;
        Vector2 d = {r*cosf(a),r*sinf(a)};
        DrawLineEx((Vector2){p.x-d.x,p.y-d.y},(Vector2){p.x+d.x,p.y+d.y},r*.24f,ink);
    }
}

void cake_icon(const Ui *ui, Vector2 center, float size)
{
    // Fit a sparkling fuse into the chocolate top of the Bakery sprite.
    ui_image(ui,ui->art->food[SPONGE_CAKE],
             (Rectangle){center.x-size*.5f,center.y-size*.5f,size,size},WHITE,true);
    Vector2 start = {center.x+.05f*size,center.y-.19f*size};
    Vector2 bend = {center.x+.02f*size,center.y-.62f*size};
    Vector2 end = {center.x+.38f*size,center.y-.49f*size};
    DrawSplineSegmentBezierQuadratic(start,bend,end,size*.067f,UI_INK);
    DrawSplineSegmentBezierQuadratic(start,bend,end,size*.026f,UI_HONEY);
    float phase = (float)(ui->game->clock.ticks % 12)*PI/6;
    twinkle(end,size*(.15f+.03f*sinf(phase)),UI_HONEY);
    DrawCircleV(end,size*.08f,UI_CORAL);
    DrawCircleV(end,size*.05f,UI_CREAM);
}

void cake_preview(Ui *ui)
{
    const Game *g = ui->game;
    int pieces = g->cake.area.count;
    int balance = g->day.jelly;
    bool afford = balance >= CAKE_JELLY_PRICE;
    if (ui->draw) {
        ui_dim(ui);
        draw_cake_targets(g,ui->art);
        Font title = ui->art->title;
        ui_panel(ui,(Rectangle){746,155,458,429});
        ui_plank(ui,(Rectangle){771,130,408,78});
        ui_text(ui,title,"Exploding cake",(Vector2){975,167},44,UI_CREAM);
        Rectangle well = {779,227,392,132};
        DrawRectangleRounded(well,.24f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(well,.24f,12,3,UI_BARK);
        cake_icon(ui,(Vector2){849,297},110);
        ui_image(ui,ui->art->ui[UI_JELLY],(Rectangle){913,242,58,58},WHITE,true);
        ui_text(ui,title,TextFormat("Cost: %d jelly",CAKE_JELLY_PRICE),(Vector2){1062,271},30,UI_CREAM);
        const char *wallet = TextFormat("Balance: %d jelly",balance);
        ui_text(ui,title,wallet,(Vector2){1033,322},ui_fit(title,wallet,26,240),UI_HONEY);
        ui_text(ui,title,TextFormat("Clear %d %s now?",pieces,pieces == 1 ? "piece" : "pieces"),
                (Vector2){975,398},36,UI_CREAM);
        ui_text(ui,ui->art->body,"Only highlighted scenery will go.",
                (Vector2){975,439},25,UI_CREAM);
        ui_text(ui,title,"Instant  /  No rewards",(Vector2){975,470},24,UI_HONEY);
        ui_plank(ui,(Rectangle){254,550,312,58});
        ui_text(ui,title,"5 × 5 clearing area",(Vector2){410,578},29,UI_CREAM);
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){774,494,154,66},"Back",(Action){ACT_CLOSE,0},true);
    const char *confirm = afford ? TextFormat("Spend %d jelly",CAKE_JELLY_PRICE) :
                                   TextFormat("Need %d more jelly",CAKE_JELLY_PRICE-balance);
    ui_bar_button(ui,UI_GREEN,(Rectangle){934,494,243,66},confirm,
                  (Action){ACT_CAKE_USE,0},pieces > 0 && afford);
}

// All particles follow the original map coordinates, even if the player
// pans during the burst. Their deterministic timing never rolls town rewards.
void cake_burst(const Ui *ui)
{
    const Game *g = ui->game;
    const CakeArea *area = &g->cake.area;
    float frame = CAKE_BURST_TICKS - (g->cake.until-g->clock.ticks) + g->clock.remainder;
    float z = zoom_scale(g->camera.zoom);
    Vector2 p = cell_screen(g->camera,area->center.x,area->center.y);
    // Toss the cake from its card and let the fuse flare on landing.
    if (cake_airborne(g)) {
        float u = frame/CAKE_TOSS_TICKS;
        float height = 4*u*(1-u);
        Vector2 center = {849+(p.x-849)*u,297+(p.y-34*z-297)*u-128*height};
        DrawEllipseV(p,(11+18*u)*z,(5+8*u)*z,Fade(UI_INK,.25f*u));
        cake_icon(ui,center,110+(68*z-110)*u+25*height);
        if (u > .6f) twinkle(center,90*z*(u-.6f),UI_CREAM);
        return;
    }
    float t = (frame-CAKE_TOSS_TICKS)/(CAKE_BURST_TICKS-CAKE_TOSS_TICKS);
    float u = fminf(1,2.4f*t);
    float spread = 1-(1-u)*(1-u);
    float r = (14 + 150*spread)*z;
    DrawEllipseV(p,r,r*.5f,Fade(UI_HONEY,.52f*(1-u)));
    DrawEllipseLinesV(p,r,r*.5f,Fade(UI_CREAM,1-u));
    for (int y = 0; y < CAKE_SIDE; ++y)
        for (int x = 0; x < CAKE_SIDE; ++x) {
            if (!area->parts[y][x]) continue;
            Vector2 root = cell_screen(g->camera,area->center.x+x-CAKE_RADIUS,
                                       area->center.y+y-CAKE_RADIUS);
            float age = t - .035f*hypotf(x-CAKE_RADIUS,y-CAKE_RADIUS);
            if (age < 0 || age > .65f) continue;
            age /= .65f;
            for (int i = 0; i < 7; ++i) {
                float a = 2*PI*i/7;
                Vector2 puff = {root.x+age*38*z*cosf(a),root.y+(18*sinf(a)-44)*age*z};
                DrawCircleV(puff,(1-age)*(10+i%3*3)*z,Fade(i%2 ? UI_CREAM : WHITE,.87f*(1-age)));
            }
        }
    const Color colors[] = {UI_HONEY,UI_CORAL,UI_AQUA,UI_CREAM};
    for (int i = 0; i < 34; ++i) {
        float a = i*2.4f, dist = z*(54+i*29%137)*(2*t-t*t);
        Vector2 q = {p.x+cosf(a)*dist,p.y+.5f*sinf(a)*dist-4*t*(1-t)*(20+i*11%100)*z};
        float size = z*(11+i%6)*(1-t);
        if (i%3 == 0) {
            ui_image(ui,ui->art->ui[UI_BUBBLE],(Rectangle){q.x-size,q.y-size,2*size,2*size},
                     Fade(WHITE,1-t),false);
        } else if (i%3 == 1) twinkle(q,size,Fade(colors[i%4],1-t));
        else DrawRectanglePro((Rectangle){q.x,q.y,size,size*.52f},(Vector2){size*.5f,size*.26f},
                              a*30+600*t,Fade(colors[i%4],1-t));
    }
    if (t < .67f) {
        float k = fminf(1,.35f+6*t)*fminf(1,(.67f-t)*5)*z;
        Vector2 center = {p.x,p.y-(33+29*t)*z};
        for (int i = 0; i < 14; ++i) {
            float a = i*2*PI/14;
            float reach = (i%2 ? 80 : 101)*k;
            Vector2 tip = {center.x+cosf(a)*reach,center.y+sinf(a)*reach*.63f};
            Vector2 b = {center.x+cosf(a-.47f)*56*k,center.y+sinf(a-.47f)*33*k};
            Vector2 c = {center.x+cosf(a+.47f)*56*k,center.y+sinf(a+.47f)*33*k};
            DrawTriangle(tip,b,c,UI_HONEY);
        }
        DrawEllipseV(center,63*k,35*k,UI_CORAL);
        ui_text(ui,ui->art->title,"POOF!",center,44*k,UI_CREAM);
    }
}
