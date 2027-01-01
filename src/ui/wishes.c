/* Wishes stay on the map. The tray displays the kitchen's actual counts;
 * carrying a meal only changes pointer state until a successful drop. */
#include "ui/widgets.h"
#include "ui/sites.h"
#include "core/counter.h"
#include "core/quests.h"
#include "render/homes.h"
#include "render/civilian.h"
#include "render/lighting.h"
#include "render/outfit_art.h"
#include "render/scenery.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>

static const int meals[] = {
    APPLE_JUICE, ORANGE_JUICE, BURGER, TOAST, SALAD, SEA_SIR_SALAD, JELLIED_TOAST, JELLY_PATTY,
    CHUM_BURGER, LEMONADE, LIMEADE, ORANGE_NUT, CITRUS_SLURVEY, KELP_SHAKE, SEA_SALT, SALTY_BANANA,
    KELP_FRIES, BANANA_BREAD
};
enum { MEALS = sizeof meals / sizeof meals[0], VISIBLE = 6, PITCH = 62 };
typedef struct {
    int food[MEALS], count, first, rows;
    Rectangle box;
} Tray;

Rectangle tray_box(void)
{
    // Reserve room for the largest tray regardless of the current scroll.
    return (Rectangle){view_bounds().x+7,116,132,460};
}

static Tray layout(const Game *g)
{
    Tray tray = {.box=tray_box()};
    for (int i = 0; i < MEALS; ++i)
        if (day_recipe(&g->day,meals[i])) tray.food[tray.count++] = meals[i];
    int visible = VISIBLE - (!lagoon_tray(g) && day_built(&g->day,FLOWER_LOT));
    tray.rows = tray.count < visible ? tray.count : visible;
    tray.first = g->tray_scroll;
    if (tray.first > tray.count-tray.rows) tray.first = tray.count-tray.rows;
    if (tray.first < 0) tray.first = 0;
    tray.box.y += (visible-tray.rows)*PITCH/2;
    tray.box.height -= (VISIBLE-tray.rows)*PITCH;
    return tray;
}

void tray_scroll_by(Game *g, int rows)
{
    if (g->mode != STORY || g->tool != BROWSE || (g->panel != NO_PANEL && !lagoon_tray(g)) ||
        g->drag_food >= 0 || showing_gifts(g)) return;
    Tray t = layout(g);
    if (rows < -t.first) rows = -t.first;
    if (rows > t.count-t.rows-t.first) rows = t.count-t.rows-t.first;
    g->tray_scroll = t.first+rows;
}

void tray_reveal(Game *g, int food)
{
    if (wish_food(food)) g->gift_tray = false;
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
    return (Vector2){t.box.x+t.box.width/2,t.box.y+82+PITCH*row};
}

Vector2 meal_center(const Game *g, int food)
{
    if (showing_gifts(g)) return (Vector2){-1,-1};
    Tray t = layout(g);
    for (int i = 0; i < t.rows; ++i)
        if (t.food[t.first+i] == food) return row_center(t,i);
    return (Vector2){-1,-1};
}

const char *meal_hint(int food)
{
    return TextFormat("Make %s at the %s",recipes[food].name,catalog[recipe_source(food)].name);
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
    if (g->house_follow) {
        const CityHome *home = city_address(g->city,g->house_follow);
        focused = home && civilian_hungry(home) && home->wish.food == food && !civilian_reserved(&g->day,food);
    }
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
        const char *label = count ? recipes[food].name : meal_hint(food);
        if (!count && city_second(g->city,recipes[food].station)) {
            int seconds;
            Action target = ui_producer_target(g,food,&seconds);
            const CityBranch *b = target.type == ACT_BRANCH_FIND ? city_branch(g->city,target.value) : NULL;
            label = TextFormat("%s %s at the %s %d",seconds == 0 ? "Collect" : seconds > 0 ? "Making" : "Make",
                               recipes[food].name,chain_name(recipes[food].station),b ? b->number : 1);
        }
        ui_text(ui,ui->art->title,label,(Vector2){x+80+ui_measure(ui->art->title,label,24).x/2,p.y},24,UI_CREAM);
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

static void gift_shelf(Ui *ui, Rectangle box)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    Font title = ui->art->title;
    int count = 1+day_built(d,PERFUME_LOT);
    float x = box.x+box.width/2;
    if (count == 1) box.y += 86;
    box.height = 49+174*count;
    ui_block(ui,box);
    if (ui->draw) {
        DrawRectangleRounded(box,.18f,12,UI_TEAK);
        ui_plank(ui,(Rectangle){box.x-2,box.y,box.width+4,47});
        ui_text(ui,title,"Gifts",(Vector2){x,box.y+22},27,UI_CREAM);
    }
    for (int i = 0; i < count; ++i) {
        int food = BOUQUET+i, who = gift_recipient(d,food);
        if (who < 0) continue;
        float y = box.y+47+i*174;
        int stock = d->kitchen.stock[food], left = d->gifts[i].cooldown;
        bool ready = gift_target(g,who,food);
        int seconds = -1;
        Action find = stock ? (Action){ACT_GIFT_FIND,food} : ui_producer_target(g,food,&seconds);
        Rectangle tile = {box.x+5,y,box.width-10,168};
        bool hot = ui_hover(ui,tile);
        if (hot) ui->act = (Action){ACT_GIFT_DRAG,food};
        if (ui->draw) {
            DrawRectangleRounded(tile,.22f,12,(Color){103,35,85,255});
            DrawRectangleRoundedLinesEx(tile,.22f,12,hot ? 4 : 2,hot ? UI_AQUA : UI_HONEY);
            const char *name = resident_names[who];
            ui_text(ui,title,name,(Vector2){x,y+17},ui_fit(title,name,22,110),UI_CREAM);
            ui_image(ui,ui->art->food[food],(Rectangle){x-50,y+28,94,71},
                     ColorAlpha(WHITE,stock && ready ? 1 : .45f),true);
            ui_key_chip(ui,TextFormat("%d",stock),(Vector2){x+34,y+85},28);
            const char *hint = left ? ui_countdown(g->fast ? (left+19)/20 : left) :
                               !stock ? (seconds == 0 ? "Job ready" : seconds > 0 ? "Making gift" : "Make gift") :
                               g->meals[who].left ? "Eating" : !ready ? "Busy" : "Drag gift";
            ui_text(ui,title,hint,(Vector2){x,y+112},22,UI_HONEY);
            if (hot && g->drag_food < 0) {
                Payout p = gift_reward(food);
                const char *label = TextFormat("%s   +%d coins   +%d XP",recipes[food].name,p.coins,p.xp);
                float width = ui_measure(title,label,24).x+32;
                DrawRectangleRounded((Rectangle){x+73,y+44,width,42},1,12,UI_SEA);
                ui_text(ui,title,label,(Vector2){x+73+width/2,y+65},24,UI_CREAM);
            }
        }
        const CityBranch *b = find.type == ACT_BRANCH_FIND ? city_branch(g->city,find.value) : NULL;
        const char *label = stock ? "Find" : b ? TextFormat("Shop %d",b->number) :
                            city_second(g->city,recipes[food].station) ? "Shop 1" : "Shop";
        ui_bar_button(ui,UI_BLUE,(Rectangle){tile.x+2,y+124,tile.width-4,43},label,find,!stock || !left);
    }
}

void meal_tray(Ui *ui)
{
    const Game *g = ui->game;
    if (!lagoon_tray(g) && day_built(&g->day,FLOWER_LOT)) {
        Rectangle box = tray_box();
        int gifts = (g->day.kitchen.stock[BOUQUET] > 0) + (g->day.kitchen.stock[CAPSIZE] > 0);
        ui_bar_button(ui,g->gift_tray ? UI_BLUE : gifts ? UI_GREEN : UI_PLANK,
                      (Rectangle){box.x-3,518,box.width+6,55},g->gift_tray ? "Wishes" : gifts ? "Gifts !" : "Gifts",
                      (Action){ACT_GIFT_TRAY,!g->gift_tray},true);
        if (g->gift_tray) {
            gift_shelf(ui,box);
            return;
        }
    }
    Tray t = layout(ui->game);
    Rectangle r = t.box;
    float x = r.x+r.width/2;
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
        ui_text(ui,ui->art->title,label,(Vector2){x,footer.y+19},scrolling ? 20 : 22,UI_CREAM);
    }
    Rectangle header = {r.x-4,r.y-1,r.width+8,54};
    if (ui_hover(ui,header)) {
        ui->act = (Action){ACT_RESIDENT,-1};
        if (ui->draw && ui->game->drag_food < 0)
            ui_text(ui,ui->art->title,"Find a wish",(Vector2){x+142,r.y+29},25,UI_CREAM);
    }
    ui_image(ui,ui->art->ui[UI_FOOD_MENU],header,WHITE,true);
    for (int i = 0; i < t.rows; ++i) tray_slot(ui,t.food[t.first+i],row_center(t,i));
    if (t.rows < t.count) {
        scroll_arrow(ui,-1,t.first>0,(Vector2){x-40,footer.y+19});
        scroll_arrow(ui,1,t.first+t.rows<t.count,(Vector2){x+40,footer.y+19});
    }
}

Rectangle wish_box(const Game *g, int who)
{
    if (lagoon_tray(g)) {
        Rectangle b = lagoon_box(g,g->destination.views[LAGOON],NULL);
        return (Rectangle){b.x+b.width/2-43,resident_shape(g,who,b).y-65,86,60};
    }
    Rectangle b = resident_box(g,who);
    if ((who == NEPTUNE || who == PEARL || who == GENE || who == MAN_RAY) && g->celebration_left[who]) {
        float side = g->walkers[who].left ? -1 : 1;
        return (Rectangle){b.x+b.width*.5f+side*(64*zoom_scale(g->camera.zoom)+44)-43,
                           b.y-18,86,60};
    }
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
    return (Rectangle){b.x+b.width/2-43,resident_shape(g,who,b).y-65,86,60};
}

static bool visible_body(const Ui *ui, Rectangle b)
{
    const Game *g = ui->game;
    // The projected foot is the depth key for both render and input.
    SceneryHit crate;
    if (pick_clutter(g,ui->art,g->pointer,&crate) &&
        cell_screen(g->camera,crate.cell.x,crate.cell.y).y >= b.y+b.height) return false;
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

static int shown_gift(const Game *g, int who)
{
    int first = gift_item(g->drag_food) ? g->drag_food : g->gift_focus;
    if (gift_item(first) && gift_target(g,who,first)) return first;
    if (gift_target(g,who,BOUQUET)) return BOUQUET;
    return gift_target(g,who,CAPSIZE) ? CAPSIZE : -1;
}

Rectangle meal_cloud_box(const Game *g, int who)
{
    Rectangle box = wish_box(g,who);
    if ((showing_gifts(g) && shown_gift(g,who) >= 0) || g->receiving[who].left) {
        float shift = box.width+8;
        if (g->receiving[who].left) shift = fmaxf(shift,50+49*zoom_scale(g->camera.zoom));
        box.x += box.x+shift+box.width < VIEW_W-view_bounds().x ? shift : -shift;
    }
    return box;
}

// Keep the clock and matching tick clear even before hovering or picking up food.
static Rectangle meal_clearance(Rectangle cloud)
{
    return (Rectangle){cloud.x-5,cloud.y-18,cloud.width+10,cloud.height+20};
}

static void reserve_neighbor(SiteLayout *sites, Rectangle box)
{
    if (sites->used < sites->capacity && CheckCollisionRecs(box,view_bounds()))
        sites->neighbors[sites->used++] = box;
}

SiteLayout sign_layout(const Game *g, const Art *art)
{
    SiteLayout sites = {0};
    int n = construction_signs(g,art,sites.signs);
    for (int i = 0; i < n; ++i) {
        Rectangle b = sites.signs[i];
        if (CheckCollisionRecs(b,view_bounds())) {
            if (countdown_hit(b,g->pointer)) sites.on_countdown = true;
            sites.signs[sites.count++] = (Rectangle){b.x-4,b.y-4,b.width+8,b.height+10};
        }
    }
    return sites;
}

SiteLayout site_layout(const Ui *ui)
{
    SiteLayout sites = sign_layout(ui->game,ui->art);
    if (sites.count && city_home_count(ui->game->city)) {
        HomeView view = scene_homes(ui->game,ui->art);
        // Each visible sprite contributes at most one rent coin or a
        // walker with a wish. Measure once for all the timer candidates.
        if (view.count) sites.neighbors = malloc(2*view.count*sizeof *sites.neighbors);
        if (sites.neighbors) {
            sites.capacity = 2*view.count;
            for (size_t i = 0; i < view.count; ++i) {
                Rectangle coin = rent_bounds(ui->game,view.items[i]);
                if (coin.width) reserve_neighbor(&sites,coin);
            }
            sites.rents = sites.used;
            for (size_t i = 0; i < view.count; ++i)
                if (view.items[i].fish) reserve_neighbor(&sites,view.items[i].box);
        }
        free_home_view(view);
    }
    return sites;
}

void free_site_layout(SiteLayout sites)
{
    free(sites.neighbors);
}

static bool occupied(const SiteLayout *sites, Rectangle box)
{
    for (int i = 0; i < sites->pickup_count; ++i)
        if (CheckCollisionRecs(box,sites->pickups[i])) return true;
    for (size_t i = 0; i < sites->rents; ++i)
        if (CheckCollisionRecs(box,sites->neighbors[i])) return true;
    return false;
}

// Project from the upper right of the sign, easing around corners. A
// pedestrian approaching from the front will usually pass on the left.
static Vector2 slide(Rectangle b, Rectangle space, float bottom)
{
    float left = b.x-space.width-space.x, right = b.x+b.width-space.x;
    float up = b.y-space.height-space.y, down = b.y+b.height-space.y;
    // When there's no room below, slide along the side instead.
    bool narrow = b.y < bottom && b.y+b.height+space.height > bottom;
    Rectangle view = view_bounds();
    float origin = space.width*.5f+b.width*.875f;
    float x = -left < origin ? -1-left/origin : 1-right/(right-left-origin);
    if (narrow && b.x-space.width < view.x+146) x = -left/(right-left);
    if (narrow && b.x+b.width+space.width > view.x+view.width) x = -right/(right-left);
    // The top edge passes through the center of the meal, below its clock.
    float top = narrow ? bottom-b.y : space.height*.4f;
    // At the bottom rail both axes could collapse to zero: two different
    // walkers then shared one corner, or jumped straight across the sign.
    // Keep an upward component to take the long way around that corner.
    float y = -1-up/top;
    if (narrow) y = fminf(-.35f,y);
    else if (y >= 0) y = 1-down/(down-up-top);
    float edge = fmaxf(fabsf(x),fabsf(y));
    if (!edge) return (Vector2){0,up};
    float dx = x < 0 ? left : right, dy = y <= 0 ? up : down;
    if (down < 0) dx *= 1+down/(VIEW_H-view.y-b.y-b.height);
    dx *= fmaxf(0,2*fabsf(x)/edge-1);
    if (narrow) dx = fminf(view.x+view.width-space.width-space.x,fmaxf(view.x+146-space.x,dx));
    return (Vector2){dx,dy*fmaxf(0,2*fabsf(y)/edge-1)};
}

// A Story resident gets the click when a civilian wish moves onto them.
// Prefer a free center, using the final positions of earlier wishes.
typedef struct {
    Rectangle boxes[2*RESIDENT_COUNT+2];
    int count;
    size_t first_wish;
} WishTargets;

static bool crowded(const SiteLayout *sites, const WishTargets *targets, Rectangle cloud)
{
    Vector2 center = {cloud.x+cloud.width/2,cloud.y+cloud.height/2};
    for (int i = 0; i < targets->count; ++i)
        if (CheckCollisionCircleRec(center,2,targets->boxes[i])) return true; // Allow for pixel rounding.
    // Two pedestrians in the same column can slide onto the same point.
    // The closest wish wins a click, so leave a small target on each.
    for (size_t i = targets->first_wish; i < sites->used; ++i) {
        Rectangle b = sites->neighbors[i];
        if (fabsf(b.x-cloud.x) < 12 && fabsf(b.y-cloud.y) < 12) return true;
    }
    return false;
}

static Rectangle street_cloud(const SiteLayout *sites, Rectangle cloud, const WishTargets *targets, bool seated)
{
    if (!sites->count) return cloud;
    Rectangle space = meal_clearance(cloud);
    Rectangle view = view_bounds();
    if (!CheckCollisionRecs(view,space)) return cloud;
    // At high zoom a sign can sit immediately above the bottom controls.
    // Approach that narrow gap from the side, easing up before the corner.
    float bottom = 578-view.y;
    for (int i = 0; i < sites->count; ++i) {
        Rectangle b = sites->signs[i];
        if (b.y >= bottom || b.y+b.height+space.height <= bottom) continue;
        float gap = fmaxf(b.x-space.x-space.width,space.x-b.x-b.width);
        float rise = space.y+space.height-bottom;
        if (rise > 0 && gap < space.width) {
            // Return to the usual position as the walker leaves the view.
            float past = fmaxf(0,space.y-b.y-b.height);
            float dy = rise*(1-fmaxf(0,gap/space.width))*(1-past/(view.y+view.height-b.y-b.height));
            space.y -= dy;
            cloud.y -= dy;
        }
    }
    Rectangle best = cloud;
    float distance = INFINITY;
    for (int i = 0; i < sites->count; ++i) {
        Rectangle b = sites->signs[i];
        // Continue along the side until the cloud leaves the viewport.
        Rectangle block = b;
        if (b.y < bottom && b.y+b.height+space.height > bottom)
            block.height = view.y+view.height-b.y;
        if (!CheckCollisionRecs(space,block)) continue;
        float left = b.x-space.width-space.x, right = b.x+b.width-space.x;
        float up = b.y-space.height-space.y, down = b.y+b.height-space.y;
        // The helper stays at his seat. Keep his wish on the near side
        // instead of sending it around the sign like a walking resident's.
        Vector2 side = {fabsf(left) < fabsf(right) ? left : right,0};
        // In a crowd try a small step along the same edge before resorting
        // to an occupied point. Keep the usual smooth path when it's free.
        float dx = cloud.width/3, dy = cloud.height/2;
        Vector2 offsets[] = {seated ? side : slide(b,space,bottom),{0,up},{left,0},{right,0},{0,down},
                             {left,up},{right,up},{left,down},{right,down},
                             {dx,up},{-dx,up},{left,dy},{left,-dy},{right,dy},{right,-dy},{dx,down},{-dx,down}};
        for (size_t j = 0; j < sizeof offsets/sizeof *offsets; ++j) {
            Vector2 d = offsets[j];
            Rectangle at = {space.x+d.x,space.y+d.y,space.width,space.height};
            bool clear = true;
            for (int k = 0; k < sites->count; ++k)
                if (k != i && CheckCollisionRecs(at,sites->signs[k])) clear = false;
            if (!clear) continue;
            Rectangle moved = {cloud.x+d.x,cloud.y+d.y,cloud.width,cloud.height};
            float cost = hypotf(d.x,d.y);
            if (at.x < view.x+146 || at.x+at.width > view.x+view.width ||
                at.y < view.y+164 || (j && at.y+at.height > bottom)) cost += 4*VIEW_W;
            if (occupied(sites,at)) cost += 2*VIEW_W;
            if (targets && crowded(sites,targets,moved)) cost += VIEW_W;
            if (!j && cost < VIEW_W) return moved;
            if (cost < distance) {
                best = moved;
                distance = cost;
            }
        }
    }
    return best;
}

// Keep a gift and the neighboring meal together. Both picking passes and
// the activity layout need the same final boxes, including during a drag.
int street_clouds(const Game *g, const SiteLayout *sites, int who, Rectangle *meal, Rectangle *gift)
{
    int food = showing_gifts(g) ? shown_gift(g,who) : -1;
    *gift = food >= 0 ? wish_box(g,who) : (Rectangle){0};
    *meal = day_hungry(&g->day,who) ? meal_cloud_box(g,who) : (Rectangle){0};
    if (!sites->count || (!meal->width && !gift->width)) return food;
    Rectangle both = meal->width ? *meal : *gift;
    if (gift->width && meal->width) {
        both.x = fminf(meal->x,gift->x);
        both.width += fabsf(meal->x-gift->x);
    }
    Rectangle at = street_cloud(sites,both,NULL,who == PATRICK && g->day.builder > 0);
    meal->x += at.x-both.x;
    meal->y += at.y-both.y;
    gift->x += at.x-both.x;
    gift->y += at.y-both.y;
    return food;
}

static float center_distance(const Game *g, Rectangle box)
{
    return hypotf(g->pointer.x-(box.x+box.width*.5f),g->pointer.y-(box.y+box.height*.5f));
}

static void wish_countdown(const Ui *ui, Rectangle cloud, int left)
{
    float x = cloud.x+cloud.width*.5f;
    DrawRectangleRounded((Rectangle){x-25,cloud.y-16,50,22},1,8,UI_SEA);
    ui_text(ui,ui->art->title,ui_countdown(left),(Vector2){x,cloud.y-6},19,
            left <= 30*SIM_HZ ? UI_CORAL : UI_HONEY);
}

static void civilian_tag(const Ui *ui, const CityHome *h, Rectangle cloud, bool hover)
{
    const Game *g = ui->game;
    float x = cloud.x+cloud.width*.5f;
    int left = WISH_TICKS-h->wish.age;
    int counter = counter_assigned(g->city,h->fish);
    const char *tag = TextFormat("%s   %s",city_first_name(h->name),ui_countdown(left));
    DrawRectangleRounded((Rectangle){x-76,cloud.y-27,152,28},1,8,UI_SEA);
    ui_text(ui,ui->art->title,tag,(Vector2){x,cloud.y-14},
            ui_fit(ui->art->title,tag,20,137),left <= 30*SIM_HZ ? UI_CORAL : UI_CREAM);
    if (counter || (g->drag_food < 0 && hover && civilian_reserved(&g->day,h->wish.food))) {
        const char *hint = counter ? counter_title(g->city,counter) : "Reserved for Story wishes";
        float width = counter ? 152 : 234;
        DrawRectangleRounded((Rectangle){x-width/2,cloud.y-53,width,26},1,8,UI_SEA);
        ui_text(ui,ui->art->title,hint,(Vector2){x,cloud.y-40},ui_fit(ui->art->title,hint,19,width-14),UI_HONEY);
    }
}

// Draw matching clouds last. Resolve both casts by distance to the nearest
// matching body or cloud, with Story winning an exact tie.
static void civilian_markers(Ui *ui, float named_distance, SiteLayout *sites, const WishTargets *targets)
{
    const Game *g = ui->game;
    if (g->mode != STORY || g->panel != NO_PANEL || g->tool != BROWSE ||
        !city_home_count(g->city) || showing_gifts(g)) return;
    bool carrying = g->drag_food >= 0;
    int best = -1;
    float nearest = INFINITY;
    enum { OTHER, BLOCKED, MATCH };
    int best_kind = OTHER;
    Rectangle view = view_bounds();
    const CityHome *followed = NULL;
    Rectangle followed_cloud = {0};
    bool followed_hover = false;
    float z = zoom_scale(g->camera.zoom);
    float width = fminf(78,fmaxf(50,z*64)), height = width*.70f;
    for (int pass = 0; pass <= (int)carrying; ++pass) {
        size_t next = targets->first_wish;
        for (size_t i = 0; i < city_home_count(g->city); ++i) {
            const CityHome *h = city_home(g->city,i);
            if (!civilian_hungry(h)) continue;
            bool matches = carrying && civilian_match(g,i,h);
            if (!sites->count && (int)matches != pass) continue;
            Vector2 pos = civilian_position(h);
            Vector2 p = cell_screen(g->camera,pos.x,pos.y);
            Rectangle cloud = {p.x-width*.5f,p.y-78*z-height-4,width,height};
            float span = civilian_width(h->look)*z;
            // Center the forgiving drag target on the walking path so
            // turning around cannot change which nearby wish wins a tie.
            Rectangle body = {p.x-span*.5f-8,p.y-78*z-5,span+16,78*z+10};
            if (!CheckCollisionRecs(view,cloud) && !CheckCollisionRecs(view,body)) continue;
            // Lay out in address order even when matching wishes paint last.
            if (sites->count) {
                if (pass && next < sites->used) cloud = sites->neighbors[next];
                else {
                    cloud = street_cloud(sites,cloud,targets,false);
                    if (sites->used < sites->capacity) sites->neighbors[sites->used++] = cloud;
                }
                ++next;
                if ((int)matches != pass) continue;
            }
            p.x = cloud.x+width/2;
            bool on_cloud = ui_hover(ui,cloud);
            bool on_body = carrying && ui_hover(ui,body);
            float distance = on_cloud ? center_distance(g,cloud) : INFINITY;
            if (on_body) distance = fminf(distance,center_distance(g,body));
            int kind = matches ? MATCH : g->drag_food == h->wish.food ? BLOCKED : OTHER;
            if ((on_cloud || on_body) && i <= INT_MAX &&
                (kind > best_kind || (kind == best_kind && distance < nearest))) {
                best = (int)i;
                best_kind = kind;
                nearest = distance;
            }
            if (!ui->draw) continue;
            Color tint = bubble_tint(g->sky_ticks);
            if (carrying && !matches) tint = ColorAlpha(tint,.35f);
            if (matches) target_light(ui,body,on_cloud || on_body);
            ui_image(ui,ui->art->ui[UI_WISH],cloud,tint,true);
            float size = height*.71f;
            ui_image(ui,ui->art->food[h->wish.food],(Rectangle){p.x-size/2,cloud.y+2,size,size},tint,false);
            bool following = g->house_follow == h->id;
            if (!carrying || matches || (following && counter_assigned(g->city,h->fish))) {
                int left = WISH_TICKS-h->wish.age;
                Rectangle bar = {p.x-width*.27f,cloud.y+height*.74f,width*.54f,5};
                DrawRectangleRounded(bar,1,6,UI_SEA);
                bar.x += 1;
                bar.y += 1;
                bar.width = (bar.width-2)*left/WISH_TICKS;
                bar.height -= 2;
                DrawRectangleRounded(bar,1,6,left <= 30*SIM_HZ ? UI_CORAL : UI_HONEY);
                bool hover = on_cloud || on_body || (g->fish_hover && g->house_hover == h->id);
                if (following) {
                    followed = h;
                    followed_cloud = cloud;
                    followed_hover = hover;
                } else if (hover) civilian_tag(ui,h,cloud,true);
                else if (left <= 30*SIM_HZ) wish_countdown(ui,cloud,left);
            }
            if (matches) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){p.x+width*.2f,cloud.y+height*.43f,27,27},WHITE,true);
        }
    }
    // Keep the destination and expiry above overlapping civilian wishes.
    if (followed) civilian_tag(ui,followed,followed_cloud,followed_hover);
    // A blocked wish explains the reservation or expiry if no one can eat.
    bool wins = best_kind == MATCH ? nearest < named_distance :
                best_kind == BLOCKED ? !isfinite(named_distance) : ui->act.type == ACT_NONE;
    if (best >= 0 && wins)
        ui->act = (Action){ACT_CIVILIAN,best};
}

static void wishes(Ui *ui, SiteLayout *sites)
{
    const Game *g = ui->game;
    bool shore = lagoon_tray(g);
    bool carrying = g->drag_food >= 0;
    // Let the world picker handle the digits. Still draw and measure each
    // wish, but don't highlight a pedestrian under the same pointer.
    bool live = ui->live;
    if (sites->on_countdown && !carrying) ui->live = false;
    Color cloud_tint = ui->draw ? bubble_tint(g->sky_ticks) : WHITE;
    int body = -1, cloud = -1, recipient = -1, heart = -1;
    float depth = -INFINITY, nearest = INFINITY;
    float closest_meal = INFINITY;
    WishTargets targets = {.first_wish=sites->used};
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
        bool gifts = showing_gifts(g);
        Rectangle box, meal;
        int gift = street_clouds(g,sites,i,&meal,&box);
        bool hungry = meal.width > 0;
        if (sites->neighbors && !gifts) {
            targets.boxes[targets.count++] = outfit_worn(&g->day,i) >= 0 ? resident_shape(g,i,b) : hit;
            if (hungry) targets.boxes[targets.count++] = meal;
        }
        bool over_meal = hungry && ui_hover(ui,meal);
        bool matches = carrying && !g->receiving[i].left &&
                       (gifts ? gift == g->drag_food : hungry && g->day.wishes[i].food == g->drag_food);
        float margin = carrying ? 12 : 0;
        bool over_body = ui_hover(ui,(Rectangle){hit.x-margin,hit.y-margin,hit.width+2*margin,hit.height+2*margin});
        if (!over_body && outfit_worn(&g->day,i) >= 0) { // A hat or wings
            Rectangle shape = resident_shape(g,i,b);
            over_body = ui_hover(ui,(Rectangle){shape.x-margin,shape.y-margin,shape.width+2*margin,shape.height+2*margin}) &&
                        resident_hit(g,i,b,g->pointer,margin);
        }
        if (over_body && b.y+b.height >= depth && (shore || resident_foreground(g,i) || visible_body(ui,b))) {
            body = i;
            depth = b.y+b.height;
        }
        bool over_wish = gifts ? gift >= 0 && ui_hover(ui,box) : over_meal;
        // A passing resident's wish can overlap another resident's body.
        // While carrying food, prefer the closest matching target under it.
        if (matches && (over_body || over_wish)) {
            float dist = over_body ? center_distance(g,hit) : INFINITY;
            if (over_wish) dist = fminf(dist,center_distance(g,gifts ? box : meal));
            if (dist < closest_meal) {
                closest_meal = dist;
                recipient = i;
            }
        }
        // A visible meal clock never makes the meal cloud a gift drop target.
        if (over_wish || (!carrying && over_meal)) {
            Rectangle target = gifts && over_wish ? box : meal;
            float dist = center_distance(g,target);
            if (dist < nearest) {
                nearest = dist;
                cloud = i;
                heart = over_wish ? gift : -1;
            }
        }
        if (!ui->draw) continue;
        if (matches || (!carrying && g->focus_left > 0 && g->focus_who == i))
            target_light(ui,b,over_body || over_wish);
        if (gift >= 0) {
            float opacity = carrying && !matches ? .45f : 1;
            DrawRectangleRounded(box,.85f,12,ColorAlpha((Color){161,43,106,255},opacity));
            DrawRectangleRoundedLinesEx(box,.85f,12,3,ColorAlpha(matches ? UI_KELP : UI_HONEY,opacity));
            ui_image(ui,ui->art->food[gift],(Rectangle){box.x+13,box.y+2,57,56},ColorAlpha(WHITE,opacity),true);
            ui_image(ui,ui->art->ui[UI_HEART],(Rectangle){box.x+55,box.y+29,35,35},ColorAlpha(WHITE,opacity),true);
        }
        if (hungry) {
            box = meal;
            Color tint = gifts || (carrying && !matches) ? ColorAlpha(cloud_tint,.62f) : cloud_tint;
            ui_image(ui,ui->art->ui[UI_WISH],box,tint,true);
            ui_image(ui,ui->art->food[g->day.wishes[i].food],
                     (Rectangle){box.x+21,box.y+2,44,45},tint,false);
            if (request_pending(&g->day,i)) {
                ui_key_chip(ui,"Q",(Vector2){box.x+13,box.y+13},25);
            } else if (day_timed_wish(&g->day,i) && (gifts || !carrying || matches)) {
                int left = WISH_TICKS-g->day.wish_age[i];
                Color ink = left <= 30*SIM_HZ ? UI_CORAL : UI_HONEY;
                Rectangle bar = {box.x+20,box.y+44,46,6};
                DrawRectangleRounded(bar,1,6,UI_SEA);
                bar.x += 1;
                bar.y += 1;
                bar.height -= 2;
                bar.width = 44.f*left/WISH_TICKS;
                DrawRectangleRounded(bar,1,6,ink);
                if (over_meal || over_body || (g->focus_left > 0 && g->focus_who == i) || left <= 30*SIM_HZ)
                    wish_countdown(ui,box,left);
            }
            if (matches && !gifts)
                ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){box.x+56,box.y+26,35,35},WHITE,true);
        }
    }
    int who = recipient >= 0 ? recipient : cloud >= 0 ? cloud : body;
    if (who >= 0) ui->act = (Action){ACT_RESIDENT,who};
    if (!carrying && heart >= 0) ui->act = (Action){ACT_GIFT_FIND,heart};
    if (!shore && g->gary.visible) {
        Rectangle pet = gary_box(g);
        targets.boxes[targets.count++] = pet;
        if (!carrying && cloud < 0 && pet.y+pet.height >= depth && ui_hover(ui,pet) &&
            (g->gary.transfer || visible_body(ui,pet)))
            ui->act = (Action){ACT_GARY,0};
    }
    if (!shore && g->winter.visitor && !g->winter.leaving) {
        Rectangle stan = stan_box(g);
        targets.boxes[targets.count++] = stan;
        if (!carrying && cloud < 0 && stan.y+stan.height >= depth && ui_hover(ui,stan) && visible_body(ui,stan))
            ui->act = (Action){ACT_STAN,0};
    }
    if (!shore) civilian_markers(ui,closest_meal,sites,&targets);
    ui->live = live;
}

void wish_markers(Ui *ui)
{
    SiteLayout sites = lagoon_tray(ui->game) ? (SiteLayout){0} : site_layout(ui);
    wishes(ui,&sites);
    free_site_layout(sites);
}

void street_wishes(Ui *ui, SiteLayout *sites)
{
    wishes(ui,sites);
    const Game *g = ui->game;
    const CityHome *home = g->house_follow ? city_address(g->city,g->house_follow) : NULL;
    if ((g->following || home) && !g->level_ticks && g->message_time <= 0 && g->panel == NO_PANEL) {
        const char *name = home ? city_first_name(home->name) : resident_mention(g->following-1);
        ui_bar_button(ui,UI_BLUE,(Rectangle){465,view_bounds().y+105,350,48},
                      TextFormat("Following %s   /   Stop",name),
                      (Action){ACT_CLOSE,0},true);
    }
}

void meal_overlay(Ui *ui)
{
    if (!ui->draw) return;
    const Game *g = ui->game;
    int who = ui->act.type == ACT_RESIDENT ? ui->act.value : -1;
    const CityHome *home = ui->act.type == ACT_CIVILIAN ? city_home(g->city,(size_t)ui->act.value) : NULL;
    bool match = day_hungry(&g->day,who) && g->day.wishes[who].food == g->drag_food;
    const char *hint = "Drop on a matching wish";
    if (gift_item(g->drag_food)) {
        int target = gift_recipient(&g->day,g->drag_food);
        if (target < 0) return;
        match = gift_target(g,who,g->drag_food);
        hint = TextFormat(match ? "Give to %s" : "Gift for %s",resident_names[target]);
    } else if (home) {
        uint64_t offer = civilian_drag_offer(g,(size_t)ui->act.value,home);
        const char *why = civilian_drop_blocker(g,home,offer);
        match = !why;
        hint = why ? why : TextFormat("Feed %s",city_first_name(home->name));
    } else if (who >= 0 && g->receiving[who].left) {
        match = false;
        hint = "Wait for the gift reaction to finish";
    } else if (who >= 0) {
        if (match) hint = TextFormat("Feed %s",resident_mention(who));
        else if (day_hungry(&g->day,who))
            hint = TextFormat("%s wants %s",resident_names[who],recipes[g->day.wishes[who].food].name);
        else hint = TextFormat("%s isn't hungry",resident_names[who]);
    }
    Vector2 p = g->pointer;
    DrawCircleV(p,9,UI_INK);
    DrawCircleV(p,6,match ? UI_KELP : who >= 0 || home ? UI_CORAL : UI_HONEY);
    Vector2 center = carried_meal(p,match && (home ? home->left : meal_left(g,who)));
    if (gift_item(g->drag_food)) {
        Texture2D item = ui->art->cast->presents[g->drag_food-BOUQUET];
        bool flip = match && meal_left(g,who);
        DrawTexturePro(item,(Rectangle){0,0,flip ? -item.width : item.width,item.height},
                       (Rectangle){center.x-37,center.y-37,74,74},(Vector2){0},0,WHITE);
    } else ui_image(ui,ui->art->food[g->drag_food],(Rectangle){center.x-37,center.y-37,74,74},WHITE,true);
    float y = view_bounds().y+(g->house_follow || g->following ? 178 : 132);
    ui_text(ui,ui->art->title,hint,(Vector2){640,y},32,
            match ? UI_KELP : who >= 0 || home ? UI_CORAL : UI_CREAM);
}
