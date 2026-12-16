/* The watch post and lifting spots sit off the buildable diamond. Foreground
 * attractions and reward bubbles still take priority over a visiting actor. */
#include "ui/widgets.h"
#include "core/level.h"

#include <math.h>
#include <stddef.h>

static void line(const Ui *ui, float x, float y, const char *text, float size, Color color)
{
    if (!ui->draw) return;
    Font font = ui->art->title;
    ui_text(ui,font,text,(Vector2){x,y},ui_fit(font,text,size,350),color);
}

static void card(const Ui *ui, float x, const char *title, bool active)
{
    if (!ui->draw) return;
    Rectangle r = {x-190,439,380,239};
    DrawRectangleRounded(r,.16f,10,UI_SEA);
    DrawRectangleRoundedLinesEx(r,.16f,10,4,active ? UI_AQUA : UI_BARK);
    line(ui,x,465,title,30,UI_CREAM);
}

static void rewards(const Ui *ui, float x, Payout pay)
{
    if (!ui->draw) return;
    const UiImage icons[] = {UI_COINS,UI_XP,UI_JELLY};
    const int amounts[] = {pay.coins,pay.xp,pay.jelly};
    x -= pay.jelly ? 102 : 51;
    for (int i = 0; i < 3; ++i, x += 102) {
        if (!amounts[i]) continue;
        ui_image(ui,ui->art->ui[icons[i]],(Rectangle){x-40,570,35,35},WHITE,false);
        ui_text(ui,ui->art->title,TextFormat("+%d",amounts[i]),(Vector2){x+20,587},24,UI_HONEY);
    }
}

static void goal(const Ui *ui, float x, float y, bool done, const char *label)
{
    if (!ui->draw) return;
    DrawCircleV((Vector2){x-161,y},9,done ? UI_KELP : UI_AQUA);
    DrawCircleV((Vector2){x-161,y},7,UI_SEA);
    if (done) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x-172,y-11,22,22},WHITE,false);
    Font font = ui->art->body;
    float size = ui_fit(font,label,22,309);
    ui_text_left(ui,font,label,(Vector2){x-142,y-size*.5f},size,done ? UI_KELP : UI_CREAM);
}

static void welcome(Ui *ui, float x)
{
    const FirstDay *d = &ui->game->day;
    bool placed = day_placed(d,GYM_LOT), built = day_built(d,GYM_LOT);
    bool fed = d->wishes[LARRY].served > 0;
    bool trained = day_larry_trained(d);
    bool claim = day_larry_ready(d);
    card(ui,x,d->larry_reward ? "Welcome gift collected!" : "Welcome Larry!",claim);
    const char *gym = built ? "Open the Gym in town" :
                      placed ? TextFormat("Gym opens in %s",ui_countdown(d->construction[GYM_LOT])) :
                      TextFormat("Build the Gym: %d coins, 10 min",GYM_PRICE);
    goal(ui,x,498,built,gym);
    goal(ui,x,525,fed,"Serve Larry's first wish");
    goal(ui,x,552,trained,"Collect a Gym or beach activity");
    rewards(ui,x,larry_gift);
    bool enabled = claim ? day_can_credit(d,larry_gift) : placed || d->kitchen.coins >= GYM_PRICE;
    const char *label = claim ? (enabled ? "Collect welcome gift" : "Balance full") :
                        placed ? "Find Gym" :
                        enabled ? "Place Gym" : TextFormat("Need %d more coins",GYM_PRICE-d->kitchen.coins);
    ui_bar_button(ui,UI_GREEN,(Rectangle){x-158,607,316,64},label,
                  (Action){claim ? ACT_LARRY_CLAIM : ACT_GYM_SITE,0},enabled);
}

static const char *busy(const Game *g, int who)
{
    int phase = g->day.work[who].phase;
    const char *name = who == LARRY ? "Larry" : "Sandy";
    if (phase == WORK_READY || phase == WORK_SPAR_READY)
        return TextFormat("Collect %s's town job",name);
    if (g->meals[who].left) return TextFormat("%s is eating",name);
    if (g->celebration_left[who]) return TextFormat("%s is celebrating",name);
    if (g->day.visits[who]) return TextFormat("%s is visiting home",name);
    if (phase != WORK_IDLE || !ui_activity_available(g,who)) return TextFormat("%s is busy",name);
    return NULL;
}

static void activity(Ui *ui, float x, int kind)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    BeachJob job = d->beach;
    bool pair = kind == CONTEST, current = job.kind == kind;
    bool ready = current && !job.travel && !job.ticks;
    Payout pay = beach_reward(kind);
    card(ui,x,pair ? "Weightlifting contest" : "Lifeguard shift",current);
    const char *duration = pair ? (g->fast ? "3 min at 20x" : "1 hour") :
                                  (g->fast ? "6 min at 20x" : "2 hours");
    if (ui->draw) {
        ui_image(ui,ui->art->people[LARRY],(Rectangle){x-168,490,71,72},WHITE,true);
        Texture2D partner = pair ? ui->art->people[SANDY] : ui->art->objects[LIFEGUARD_TOWER];
        ui_image(ui,partner,(Rectangle){x-108,490,65,72},WHITE,true);
        line(ui,x+65,502,pair ? "Larry + Sandy" : "Larry on patrol",24,UI_CREAM);
        line(ui,x+65,529,duration,22,UI_AQUA);
        if (current && !ready) {
            float fraction = job.travel > 0 ? 1-job.travel/(float)BEACH_TRAVEL :
                             1-job.ticks/(float)(pair ? CONTEST_TICKS : GUARD_TICKS);
            Rectangle bar = {x-36,555,202,7};
            DrawRectangleRounded(bar,1,8,UI_INK);
            bar.width *= fraction;
            if (bar.width > 0) DrawRectangleRounded(bar,1,8,job.travel ? UI_HONEY : UI_KELP);
        } else if (pair) {
            line(ui,x+65,553,"Team: +20 coins, 5 XP, 1 jelly",17,UI_KELP);
        } else {
            line(ui,x+65,553,"No tower needed",19,UI_KELP);
        }
    }
    rewards(ui,x,pay);
    const char *reason = NULL;
    if (ready) {
        if (!day_can_credit(d,pay)) reason = "Balance full";
    } else if (current && job.travel == BEACH_APPROACH) {
        reason = "Walking to sign";
    } else if (current) {
        reason = TextFormat("%s  %s",job.travel ? "Arriving" : pair ? "Lifting" : "On duty",
                            ui_countdown(job.travel ? job.travel : job.ticks));
    } else if (job.kind) {
        reason = job.travel || job.ticks ? "Larry is busy" : "Collect beach reward";
    } else if (!day_built(d,GYM_LOT)) {
        reason = "Open the Gym first";
    } else if (pair && !day_present(d,SANDY)) {
        reason = "Build the Treedome";
    } else {
        reason = busy(g,LARRY);
        if (!reason && pair) reason = busy(g,SANDY);
    }
    const char *label = ready ? "Collect" : pair ? "Start contest" : "Start shift";
    ui_activity_button(ui,UI_GREEN,(Rectangle){x-158,607,316,64},reason ? reason : label,
                       (Action){ready ? ACT_BEACH_CLAIM : ACT_BEACH_START,kind},!reason,
                       job.cooldown[kind-1]);
}

void beach_panel(Ui *ui)
{
    Rectangle panel = {22,410,1236,300};
    ui_block(ui,panel);
    ui_panel(ui,panel);
    welcome(ui,243);
    activity(ui,640,LIFEGUARD);
    activity(ui,1037,CONTEST);
    if (ui->draw && ui_hover(ui,(Rectangle){847,439,380,239})) {
        Rectangle detail = {809,302,383,101};
        DrawRectangleRounded(detail,.24f,10,UI_SEA);
        DrawRectangleRoundedLinesEx(detail,.24f,10,3,UI_HONEY);
        line(ui,1000,325,"Larry: 65 coins + 14 XP",22,UI_CREAM);
        line(ui,1000,353,"Sandy: 40 coins + 10 XP",22,UI_CREAM);
        line(ui,1000,380,"Team: 20 coins + 5 XP + 1 jelly",22,UI_HONEY);
    }
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1232,425},66,NULL,(Action){ACT_CLOSE,0},true);
}

static void barbell(Vector2 center, float z, bool sandy, bool behind)
{
    Color iron = {39,38,64,255}, steel = {90,104,144,255};
    float x = center.x, y = center.y, width = (sandy ? 49 : 68)*z;
    if (behind) {
        DrawLineEx((Vector2){x-width,y},(Vector2){x+width,y},6*z,iron);
        DrawLineEx((Vector2){x-width,y},(Vector2){x+width,y},3*z,LIGHTGRAY);
        return;
    }
    for (int side = -1; side <= 1; side += 2) {
        // Outside the gloves the sleeves and plates sit in front of the tail.
        if (sandy) {
            Vector2 a = {x+side*26*z,y}, b = {x+side*width,y};
            DrawLineEx(a,b,6*z,iron);
            DrawLineEx(a,b,3*z,LIGHTGRAY);
        }
        for (int i = 0; i < 2; ++i) {
            float h = (sandy ? 13 : 17)*z-i*4*z;
            Vector2 p = {x+side*(width-(15-8*i)*z),y};
            DrawEllipseV(p,7*z,h,iron);
            DrawEllipseV(p,5*z,h-2*z,steel);
            DrawEllipseV((Vector2){p.x-z,y-h*.45f},2*z,h*.27f,UI_AQUA);
        }
    }
}

void beach_actors(Ui *ui, TownCamera camera)
{
    const Game *g = ui->game;
    BeachJob job = g->day.beach;
    if (!g->day.larry_met || job.travel == BEACH_APPROACH || job.travel > BEACH_TRAVEL-SIGN_STEP ||
        (!job.travel && !job.ticks && day_built(&g->day,GYM_LOT))) return;
    float z = zoom_scale(camera.zoom);
    Vector2 origin = cell_screen(camera,6.5f,6.5f);
    float t = (g->clock.ticks%(SIM_HZ*600)+g->clock.remainder)/SIM_HZ;
    float travel = fmaxf(0,(job.travel-g->clock.remainder)/(BEACH_TRAVEL-SIGN_STEP));
    float visible = fminf(1,(1-travel)*8);
    bool pair = job.kind == CONTEST;
    bool active = !job.travel && job.ticks > 0;
    // Approach parallel to the back edge (y = x/2 - 224), keeping both
    // sets of feet on the narrow strip between the building sites and pier.
    for (int i = 0; i < (pair ? 2 : 1); ++i) {
        bool sandy = i == 1;
        float x = (pair ? (sandy ? 344 : 194) : 383) + 145*travel;
        float y = x*.5f-(pair ? (sandy ? 277 : 252) : 262);
        Vector2 feet = {origin.x+x*z,origin.y+y*z};
        float w = (sandy ? 74 : 92)*z;
        float h = (sandy ? 78 : 96)*z;
        if (ui->draw) DrawEllipseV(feet,w*.39f,7*z,ColorAlpha(UI_BARK,.30f*visible));
        if (job.travel) feet.y -= 4*z*fabsf(sinf(t*10));
        Rectangle box = {feet.x-w*.5f,feet.y-h,w,h};
        bool left = job.travel || sandy || (!pair && (!active || patrol_left(t)));
        Rectangle hit = box;
        if (active && !pair) {
            hit.width += 22*z;
            if (left) hit.x -= 22*z;
        }
        if (g->destination.mode == DEST_BROWSE && ui_hover(ui,hit))
            ui->act = (Action){ACT_BEACH_PANEL,0};
        if (!ui->draw) continue;
        int who = sandy ? SANDY : LARRY;
        // A behind-the-neck press: the shaft passes behind the head and palms.
        Vector2 center = actor_anchor(ui->art,who,box,left);
        if (active && pair) barbell(center,z,sandy,true);
        draw_actor(ui->art,who,box,left,ColorAlpha(WHITE,visible));
        if (active && pair) barbell(center,z,sandy,false);
    }
}
