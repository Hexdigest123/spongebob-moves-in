/* Wishes stay on the map. The tray displays the kitchen's actual counts;
 * carrying a meal only changes pointer state until a successful drop. */
#include "ui/widgets.h"
#include "render/lighting.h"

#include <math.h>

static const int meals[] = {
    APPLE_JUICE, ORANGE_JUICE, BURGER, TOAST, SALAD, SEA_SIR_SALAD, JELLIED_TOAST, JELLY_PATTY,
    CHUM_BURGER, LEMONADE, LIMEADE, ORANGE_NUT, CITRUS_SLURVEY, KELP_SHAKE
};
enum { MEALS = sizeof meals / sizeof meals[0], VISIBLE = 6, PITCH = 62 };
typedef struct {
    int food[MEALS], count, first, rows;
    Rectangle box;
} Tray;

Rectangle tray_box(void)
{
    // Reserve room for the largest tray regardless of the current scroll.
    return (Rectangle){7,116,132,460};
}

static Tray layout(const Game *g)
{
    Tray tray = {.box=tray_box()};
    for (int i = 0; i < MEALS; ++i)
        if (day_recipe(&g->day,meals[i])) tray.food[tray.count++] = meals[i];
    tray.rows = tray.count < VISIBLE ? tray.count : VISIBLE;
    tray.first = g->tray_scroll;
    if (tray.first > tray.count-tray.rows) tray.first = tray.count-tray.rows;
    if (tray.first < 0) tray.first = 0;
    tray.box.y += (VISIBLE-tray.rows)*PITCH/2;
    tray.box.height -= (VISIBLE-tray.rows)*PITCH;
    return tray;
}

void tray_scroll_by(Game *g, int rows)
{
    if (g->mode != STORY || g->tool != BROWSE || (g->panel != NO_PANEL && !lagoon_tray(g)) ||
        g->drag_food >= 0) return;
    Tray t = layout(g);
    if (rows < -t.first) rows = -t.first;
    if (rows > t.count-t.rows-t.first) rows = t.count-t.rows-t.first;
    g->tray_scroll = t.first+rows;
}

void tray_reveal(Game *g, int food)
{
    Tray t = layout(g);
    for (int i = 0; i < t.count; ++i) {
        if (t.food[i] != food) continue;
        if (i < t.first) g->tray_scroll = i;
        else if (i >= t.first+t.rows) g->tray_scroll = i-t.rows+1;
        return;
    }
}

static Vector2 row_center(Tray t, int row)
{
    return (Vector2){73,t.box.y+82+PITCH*row};
}

Vector2 meal_center(const Game *g, int food)
{
    Tray t = layout(g);
    for (int i = 0; i < t.rows; ++i)
        if (t.food[t.first+i] == food) return row_center(t,i);
    return (Vector2){-1,-1};
}

static void tray_slot(Ui *ui, int food, Vector2 p)
{
    const Game *g = ui->game;
    int count = g->day.kitchen.stock[food];
    float x = p.x, width = 106;
    bool hot = ui_hover(ui,(Rectangle){x-width/2-4,p.y-30,width+8,60});
    if (hot) ui->act = (Action){ACT_MEAL,food};
    if (!ui->draw) return;
    int who = lagoon_tray(g) ? g->day.lagoon.visitor : g->focus_who;
    bool focused = (lagoon_tray(g) || g->focus_left > 0) && meal_target(g,who) &&
                   day_hungry(&g->day,who) && g->day.wishes[who].food == food;
    bool carrying = g->drag_food == food;
    bool lit = focused || hot || carrying;
    Rectangle well = {x-width/2,p.y-27,width,54};
    DrawRectangleRounded(well,.42f,12,UI_INK);
    DrawRectangleRounded((Rectangle){well.x+3,well.y+4,width-6,47},.4f,12,
                         count ? (Color){24,98,118,255} : UI_BARK);
    DrawRectangleRoundedLinesEx(well,.42f,12,lit ? 4 : 2,lit ? UI_AQUA : UI_HONEY);
    float r = hot && count && !carrying ? 28 : 26;
    Color tint = !count ? (Color){210,196,171,174} : carrying ? ColorAlpha(WHITE,.4f) : WHITE;
    ui_image(ui,ui->art->food[food],(Rectangle){x-r-17,p.y-r,2*r,2*r},tint,true);
    const char *amount = TextFormat("%d",count);
    if (count > 99) {
        Vector2 center = {x+28,p.y+6};
        ui_text(ui,ui->art->title,amount,center,ui_fit(ui->art->title,amount,20,43),UI_HONEY);
    }
    else
        ui_key_chip(ui,amount,(Vector2){x+28,p.y+6},29);
    if (hot && !carrying) {
        const char *label = recipes[food].name;
        if (!count) {
            if (food == TOAST) label = "Bake Toast at the Bakery";
            else if (food == SEA_SIR_SALAD) label = "Cook Sea Sir Salad at the Krusty Krab";
            else if (food == JELLIED_TOAST) label = "Make Jellied Toast in the Pineapple";
            else if (food == JELLY_PATTY) label = "Cook a Jelly Patty at the Krusty Krab";
            else if (food == CHUM_BURGER) label = "Cook at the Chum Bucket";
            else if (food == KELP_SHAKE) label = "Blend kelp at KelpShake";
            else if (recipes[food].station == JUICER) label = TextFormat("Make %s at the Juice Bar",label);
            else label = "Cook at the Krusty Krab";
        }
        ui_text(ui,ui->art->title,label,(Vector2){153+ui_measure(ui->art->title,label,24).x/2,p.y},24,UI_CREAM);
    }
}

static void scroll_arrow(Ui *ui, int dir, bool enabled, Vector2 p)
{
    Rectangle hit = {p.x-21,p.y-18,42,36};
    bool hot = ui_hover(ui,hit) && enabled;
    if (hot) ui->act = (Action){ACT_TRAY_SCROLL,dir};
    if (!ui->draw) return;
    Color ink = hot ? WHITE : enabled ? UI_HONEY : ColorAlphaBlend(UI_BARK,ColorAlpha(UI_PARCH,.45f),WHITE);
    DrawRectangleRounded((Rectangle){p.x-17,p.y-13,34,26},.65f,8,hot ? UI_SEA : UI_BARK);
    // Both arms share the full miter. Rotate the same strip for the up arrow.
    Vector2 chevron[] = {
        {p.x+10*dir,p.y-3*dir}, {p.x+7*dir,p.y-6*dir},
        {p.x,p.y+7*dir},        {p.x,p.y+1*dir},
        {p.x-10*dir,p.y-3*dir}, {p.x-7*dir,p.y-6*dir}
    };
    DrawTriangleStrip(chevron,6,ink);
}

void meal_tray(Ui *ui)
{
    Tray t = layout(ui->game);
    Rectangle r = t.box;
    ui_block(ui,r);
    Rectangle footer = {r.x,r.y+r.height-38,r.width,38};
    if (ui->draw) {
        DrawRectangleRounded((Rectangle){r.x+2,r.y+28,r.width,r.height-26},.17f,10,ColorAlpha(BLACK,.3f));
        DrawRectangleRounded((Rectangle){r.x+2,r.y+30,r.width-4,r.height-56},.14f,10,UI_TEAK);
        for (int i = 0; i < t.rows; ++i)
            ui_nine(ui,ui->art->ui[UI_WISH_TAB],(Rectangle){r.x+3,r.y+49+PITCH*i,r.width-6,PITCH+4},.22f,.6f,WHITE);
        ui_nine(ui,ui->art->ui[UI_WISH_FOOTER],footer,.15f,.4f,WHITE);
        bool scrolling = t.count > t.rows;
        const char *label = scrolling ? TextFormat("%d-%d",t.first+1,t.first+t.rows) : "Drag to feed";
        ui_text(ui,ui->art->title,label,(Vector2){73,footer.y+19},scrolling ? 20 : 22,UI_CREAM);
    }
    Rectangle header = {r.x-4,r.y-1,r.width+8,54};
    if (ui_hover(ui,header)) {
        ui->act = (Action){ACT_RESIDENT,-1};
        if (ui->draw && ui->game->drag_food < 0)
            ui_text(ui,ui->art->title,"Find a wish",(Vector2){215,r.y+29},25,UI_CREAM);
    }
    ui_image(ui,ui->art->ui[UI_FOOD_MENU],header,WHITE,true);
    for (int i = 0; i < t.rows; ++i) tray_slot(ui,t.food[t.first+i],row_center(t,i));
    if (t.rows < t.count) {
        scroll_arrow(ui,-1,t.first>0,(Vector2){33,footer.y+19});
        scroll_arrow(ui,1,t.first+t.rows<t.count,(Vector2){113,footer.y+19});
    }
}

Rectangle wish_box(const Game *g, int who)
{
    if (lagoon_tray(g)) {
        Rectangle b = lagoon_box(g,g->destination.views[LAGOON],NULL);
        return (Rectangle){b.x+b.width/2-43,b.y-65,86,60};
    }
    Rectangle b = resident_box(g,who);
    if ((who == SANDY || who == SPONGEBOB) && g->day.work[SANDY].phase == WORK_SPAR) {
        float z = zoom_scale(g->camera.zoom);
        float x = b.x+b.width/2+(who == SANDY ? 1 : -1)*fmaxf(24,18*z);
        return (Rectangle){x-43,b.y+b.height-116*z-63,86,60};
    }
    if (who == PATRICK && g->day.work[who].phase == WORK_OUTSIDE) {
        // Keep the entire rep visible. Put the wish on the free side at
        // eye level, even when the rock almost reaches the top of the view.
        float cx = b.x+b.width/2, dx = 63*zoom_scale(g->camera.zoom)+43;
        return (Rectangle){cx+(cx > VIEW_W/2 ? -dx : dx)-43,b.y-10,86,60};
    }
    return (Rectangle){b.x+b.width/2-43,b.y-65,86,60};
}

static bool visible_body(const Ui *ui, Rectangle b)
{
    const Game *g = ui->game;
    // The projected foot is the depth key for both render and input.
    int hit = pick_object(g,ui->art,g->pointer);
    if (hit < 0) return true;
    Object o = g->town.objects[hit];
    Footprint f = town_footprint(&g->town,footprints,hit);
    return cell_screen(g->camera,o.x+(f.w-1)/2.f,o.y+(f.h-1)/2.f).y < b.y+b.height;
}

static void target_light(const Ui *ui, Rectangle b, bool hot)
{
    Vector2 feet = {b.x+b.width/2,b.y+b.height};
    float time = (float)(ui->game->clock.ticks % (SIM_HZ*2)) / SIM_HZ;
    float radius = fmaxf(31,b.width*.65f) + 3*sinf(time*PI*3);
    Color color = hot ? UI_KELP : UI_HONEY;
    DrawEllipseV(feet,radius,radius*.37f,ColorAlpha(color,.28f));
    for (int i = 0; i < 3; ++i)
        DrawEllipseLinesV(feet,radius+i,radius*.37f+i,color);
}

void wish_markers(Ui *ui)
{
    const Game *g = ui->game;
    bool shore = lagoon_tray(g);
    bool carrying = g->drag_food >= 0;
    Color cloud_tint = ui->draw ? bubble_tint(g->sky_ticks) : WHITE;
    int body = -1, cloud = -1, recipient = -1;
    float depth = -INFINITY, nearest = INFINITY;
    float closest_meal = INFINITY;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (shore ? !meal_target(g,i) : !resident_available(g,i)) continue;
        Rectangle b = shore ? lagoon_box(g,g->destination.views[LAGOON],NULL) : resident_box(g,i);
        if (shore && !b.width) continue;
        Rectangle hit = b;
        if (is_bot(i) && ui->art->cast && bot_performance_frame(g,i) >= 0) {
            Rectangle bounds = ui->art->cast->bot_bounds[i-BOT_RED];
            if (bounds.width > 0) {
                float x = g->walkers[i].left ? -bounds.x-bounds.width : bounds.x;
                hit = (Rectangle){b.x+b.width*.5f+x*b.height,b.y+b.height*(1+bounds.y),
                                  bounds.width*b.height,bounds.height*b.height};
            }
        }
        bool hungry = day_hungry(&g->day,i);
        Rectangle box = wish_box(g,i);
        bool matches = carrying && hungry && g->day.wishes[i].food == g->drag_food;
        float margin = carrying ? 12 : 0;
        bool over_body = ui_hover(ui,(Rectangle){hit.x-margin,hit.y-margin,hit.width+2*margin,hit.height+2*margin});
        if (over_body && b.y+b.height >= depth && (shore || resident_foreground(g,i) || visible_body(ui,b))) {
            body = i;
            depth = b.y+b.height;
        }
        bool over_wish = hungry && ui_hover(ui,box);
        // A passing resident's wish can overlap another resident's body.
        // While carrying food, prefer the closest matching target under it.
        if (matches && (over_body || over_wish)) {
            float dist = over_body ? hypotf(g->pointer.x-hit.x-hit.width/2,g->pointer.y-hit.y-hit.height/2) : INFINITY;
            if (over_wish) dist = fminf(dist,hypotf(g->pointer.x-box.x-43,g->pointer.y-box.y-30));
            if (dist < closest_meal) {
                closest_meal = dist;
                recipient = i;
            }
        }
        if (over_wish) {
            float dist = hypotf(g->pointer.x-box.x-43,g->pointer.y-box.y-30);
            if (dist < nearest) {
                nearest = dist;
                cloud = i;
            }
        }
        if (!ui->draw) continue;
        if (matches || (!carrying && g->focus_left > 0 && g->focus_who == i))
            target_light(ui,b,over_body || over_wish);
        if (hungry) {
            Color tint = carrying && !matches ? ColorAlpha(cloud_tint,.62f) : cloud_tint;
            ui_image(ui,ui->art->ui[UI_WISH],box,tint,true);
            ui_image(ui,ui->art->food[g->day.wishes[i].food],
                     (Rectangle){box.x+21,box.y+2,44,45},tint,false);
            if (day_timed_wish(&g->day,i) && (!carrying || matches)) {
                int left = WISH_TICKS-g->day.wish_age[i];
                Color ink = left <= 30*SIM_HZ ? UI_CORAL : UI_HONEY;
                Rectangle bar = {box.x+20,box.y+44,46,6};
                DrawRectangleRounded(bar,1,6,UI_SEA);
                bar.x += 1;
                bar.y += 1;
                bar.height -= 2;
                bar.width = 44.f*left/WISH_TICKS;
                DrawRectangleRounded(bar,1,6,ink);
                if (over_wish || over_body || (g->focus_left > 0 && g->focus_who == i) || left <= 30*SIM_HZ) {
                    DrawRectangleRounded((Rectangle){box.x+18,box.y-16,50,22},1,8,UI_SEA);
                    ui_text(ui,ui->art->title,ui_countdown(left),(Vector2){box.x+43,box.y-6},19,ink);
                }
            }
            if (matches)
                ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){box.x+56,box.y+26,35,35},WHITE,true);
        }
    }
    int who = recipient >= 0 ? recipient : cloud >= 0 ? cloud : body;
    if (who >= 0) ui->act = (Action){ACT_RESIDENT,who};
    if (!shore && g->gary.visible && !carrying && cloud < 0) {
        Rectangle pet = gary_box(g);
        if (pet.y+pet.height >= depth && ui_hover(ui,pet) && (g->gary.transfer || visible_body(ui,pet)))
            ui->act = (Action){ACT_GARY,0};
    }
}

void meal_overlay(Ui *ui)
{
    if (!ui->draw) return;
    const Game *g = ui->game;
    int who = ui->act.type == ACT_RESIDENT ? ui->act.value : -1;
    bool match = day_hungry(&g->day,who) && g->day.wishes[who].food == g->drag_food;
    const char *hint = "Drop on a matching wish";
    if (who >= 0) {
        if (match) hint = TextFormat("Feed %s",resident_names[who]);
        else if (day_hungry(&g->day,who))
            hint = TextFormat("%s wants %s",resident_names[who],recipes[g->day.wishes[who].food].name);
        else hint = TextFormat("%s isn't hungry",resident_names[who]);
    }
    Vector2 p = g->pointer;
    DrawCircleV(p,9,UI_INK);
    DrawCircleV(p,6,match ? UI_KELP : who >= 0 ? UI_CORAL : UI_HONEY);
    Vector2 center = carried_meal(p,match && meal_left(g,who));
    ui_image(ui,ui->art->food[g->drag_food],(Rectangle){center.x-37,center.y-37,74,74},WHITE,true);
    ui_text(ui,ui->art->title,hint,(Vector2){640,132},32,
            match ? UI_KELP : who >= 0 ? UI_CORAL : UI_CREAM);
}
