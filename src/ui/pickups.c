#include "ui/widgets.h"
#include "render/lighting.h"
#include "render/scenery.h"

#include <math.h>
#include <stddef.h>

static double seconds(const Game *g)
{
    return ((double)g->clock.ticks + g->clock.remainder) / SIM_HZ;
}

static Rectangle square(Vector2 p, float r)
{
    return (Rectangle){p.x-r, p.y-r, 2*r, 2*r};
}

static Vector2 between(Vector2 a, Vector2 b, float t)
{
    return (Vector2){a.x + (b.x-a.x)*t, a.y + (b.y-a.y)*t};
}

static void sparkle(Vector2 p, float r, Color color)
{
    if (r < 1) return;
    Vector2 tips[] = {{p.x,p.y-r}, {p.x-r*.75f,p.y}, {p.x,p.y+r}, {p.x+r*.75f,p.y}};
    for (int i = 0; i < 4; ++i) {
        Vector2 a = tips[i], b = tips[(i+1)%4];
        Vector2 notch = between(p, between(a,b,.5f), .38f);
        DrawTriangle(p,a,notch,color);
        DrawTriangle(p,notch,b,color);
    }
}

typedef struct {
    Vector2 source, center;
    Action action;
    int food;
    float radius;
} Marker;

typedef struct {
    Rectangle view;
    Marker markers[PICKUP_CAPACITY];
    Rectangle reserved[3+FIND_COUNT];
    int count, occupied;
    float radius;
} Layout;

// Keep the full hover envelope free, including bob travel. Search outwards
// from the preferred point only when another marker or resident is in the way.
static bool free_center(const Layout *layout, Vector2 target, Vector2 *center)
{
    float r = layout->radius + 6;
    Rectangle view = layout->view;
    float left = view.x+r+5, right = VIEW_W-left;
    float top = view.y+118+r, bottom = 566-view.y-r;
    target.x = fminf(right, fmaxf(left, target.x));
    target.y = fminf(bottom, fmaxf(top, target.y));
    float step = r*.5f;
    float cost = INFINITY;
    for (int ring = 0; ring*step < cost && ring*step < view.width; ++ring) {
        for (int y = -ring; y <= ring; ++y) {
            for (int x = -ring; x <= ring; ++x) {
                if (y != -ring && y != ring && x != -ring && x != ring) continue;
                Vector2 p = {target.x+x*step, target.y+y*step};
                if (p.x < left || p.x > right || p.y < top || p.y > bottom) continue;
                float distance = hypotf(x*step, y*step);
                if (distance >= cost) continue;
                bool clear = true;
                for (int i = 0; clear && i < layout->occupied; ++i)
                    clear = !CheckCollisionCircleRec(p,r,layout->reserved[i]);
                for (int i = 0; clear && i < layout->count; ++i) {
                    Marker other = layout->markers[i];
                    clear = hypotf(p.x-other.center.x,p.y-other.center.y) >= r + other.radius + 6;
                }
                if (clear) {
                    *center = p;
                    cost = distance;
                }
            }
        }
    }
    return isfinite(cost);
}

static void add_marker(Layout *layout, Vector2 source, Vector2 target, ActionType type, int slot, int food)
{
    Vector2 center;
    if (layout->count == PICKUP_CAPACITY || !free_center(layout,target,&center)) return;
    layout->markers[layout->count++] = (Marker){source,center,{type,slot},food,layout->radius};
}

static Station building_station(int kind)
{
    switch (kind) {
    case KRUSTY_KRAB: return GRILL;
    case BAKERY: return OVEN;
    case PINEAPPLE: return HOME_KITCHEN;
    case MARKET: return FRUIT;
    case JUICE_BAR: return JUICER;
    case KELPSHAKE: return SHAKE_BAR;
    case ICE_CREAM: return FREEZER;
    case FLOWER_SHOP: return FLORIST;
    case PERFUME_SHOP: return PERFUMERY;
    case CHUMINATOR: return CHUM_MILL;
    case CHUM_BUCKET: return CHUM_GRILL;
    default: return STATION_COUNT;
    }
}

// A roof or crown can be visible even when the base is below the screen.
static bool visible_column(Rectangle view, Vector2 base, float top)
{
    return base.x >= view.x && base.x < view.x+view.width &&
           base.y >= view.y && top < view.y+view.height;
}

static void place_markers(Layout *layout, const Ui *ui)
{
    static const float roof_height[KIND_COUNT] = {
        [PINEAPPLE] = 151, [DAVE_HOME] = 165, [ROCK_HOME] = 76, [MOAI] = 130,
        [BAKERY] = 114, [KRUSTY_KRAB] = 107, [MARKET] = 180, [JUICE_BAR] = 128, [KELPSHAKE] = 199,
        [ICE_CREAM] = 93, [ANCHOR_HOME] = 154, [CINEMA] = 126, [JAIL] = 144,
        [FLOWER_SHOP] = 119, [PERFUME_SHOP] = 168,
        [TREEDOME] = 156, [JUDY_HOME] = 165, [HARRY_HOME] = 160, [GYM] = 119, [PUFF_HOME] = 108,
        [CHUMINATOR] = 96, [CHUM_BUCKET] = 163, [WORKSHOP] = 129, [POLICE_STATION] = 138,
    };
    const Game *g = ui->game;
    Rectangle view = layout->view;
    // Keep targets stable and exposed while successive collection toasts fade.
    layout->reserved[layout->occupied++] = (Rectangle){262,view.y+110,756,52};
    layout->reserved[layout->occupied++] = tray_box();
    for (int i = 0; i < FIND_COUNT; ++i)
        if (g->day.finds.item[i].tile) layout->reserved[layout->occupied++] = ground_find_box(g,i);
    if (g->activity_open && g->focus_left > 0 && resident_available(g,g->focus_who))
        layout->reserved[layout->occupied++] = g->activity_box;
    // Keep building targets stationary as pedestrians walk past. During
    // meal dragging these bubbles yield to the moving wish clouds instead.
    float z = zoom_scale(g->camera.zoom);
    float r = layout->radius = fminf(32, 18+8*z);
    const Job *jobs = g->day.kitchen.jobs;
    int plot = 0;
    for (int i = 0; i < g->town.count; ++i) {
        Object o = g->town.objects[i];
        if (o.kind == NET_STORE) continue;
        int lot = 0;
        while (lot < LOT_COUNT && lot_kinds[lot] != o.kind) ++lot;
        if (o.kind != GARDEN && o.kind != KRUSTY_KRAB && lot == LOT_COUNT) continue;
        Footprint f = town_footprint(&g->town,footprints,i);
        Vector2 p = cell_screen(g->camera,o.x+(f.w-1)/2.f,o.y+(f.h-1)/2.f);
        if (o.kind == GARDEN || o.kind == FLOWER_POT) {
            bool pot = o.kind == FLOWER_POT;
            int slot = pot ? job_slot(POTS,i-day_lot_index(&g->day,FIRST_POT)) : job_slot(FARM,plot++);
            if (slot < 0 || !in_view(p) || jobs[slot].food < 0 || jobs[slot].ticks) continue;
            // Fan out from the back, left and right plots of the starter patch.
            float side = slot == 1 ? -1 : slot == 2 ? 1 : 0;
            Vector2 target = {p.x + side*(r+12), pot ? p.y-r-76*z : p.y-(side ? r+14 : 2*r+20)-10*z};
            add_marker(layout,p,target,ACT_COLLECT,slot,jobs[slot].food);
            continue;
        }

        // Cull before adjusting for the HUD or spreading out jobs.
        Vector2 roof = {p.x,p.y - z*roof_height[o.kind]};
        if (o.kind == ROCK_HOME && g->day.work[PATRICK].phase == WORK_OUTSIDE)
            roof.y -= 86*z;
        if (!visible_column(view,p,roof.y)) continue;
        Vector2 target = {roof.x,roof.y-r-15};
        if (o.kind == POLICE_STATION) {
            for (int who = OFFICER_TALL; who <= OFFICER_SHORT; ++who) {
                if (day_rent_left(&g->day,who)) continue;
                target.x = roof.x + (who == OFFICER_TALL ? -1 : 1)*(r+9);
                add_marker(layout,roof,target,ACT_POLICE_RENT,who,-1);
            }
            continue;
        }
        Station station = building_station(o.kind);
        if (station == STATION_COUNT) {
            if (!day_rent_left(&g->day,day_tenant(lot)))
                add_marker(layout,roof,target,ACT_RENT,lot,-1);
            continue;
        }
        // Keep the remaining bubbles under the player's cursor as the
        // neighboring slots are collected. Reserve position zero for home rent.
        int home = station == HOME_KITCHEN;
        int slots = day_slots(&g->day,station) + home;
        int width = slots > 6 ? 4 : 3;
        for (int j = 0; j < slots; ++j) {
            int row = j / width;
            int columns = row ? slots - width : (slots < width ? slots : width);
            target.x = roof.x + (2*(j%width)-columns+1)*(r+8);
            target.y = roof.y - r - 15 - row*2*(r+8);
            if (home && !j) {
                if (!day_rent_left(&g->day,SPONGEBOB))
                    add_marker(layout,roof,target,ACT_RENT,lot,-1);
            } else {
                int slot = job_slot(station,j-home);
                if (jobs[slot].food >= 0 && !jobs[slot].ticks)
                    add_marker(layout,roof,target,ACT_COLLECT,slot,jobs[slot].food);
            }
        }
    }

    for (size_t i = 0; i < city_branch_count(g->city); ++i) {
        const CityBranch *b = city_branch(g->city,i);
        if (b->construction || b->id == g->branch_moving) continue;
        int kind = chain_kind(b->station);
        Footprint f = oriented(footprints[kind],b->facing);
        Vector2 roof = cell_screen(g->camera,b->at.x+(f.w-1)*.5f,b->at.y+(f.h-1)*.5f);
        float height = b->station == GRILL ? 138 : roof_height[kind];
        if (!visible_column(view,roof,roof.y-height*z)) continue;
        roof.y -= height*z;
        for (int j = 0; j < b->slots; ++j) {
            Job job = b->jobs[j];
            if (job.food < 0 || job.ticks) continue;
            Vector2 target = {roof.x+(2*j-b->slots+1)*(r+8),roof.y-r-15};
            add_marker(layout,roof,target,ACT_BRANCH_PICKUP,(int)i*BRANCH_JOB_COUNT+j,job.food);
        }
    }

    // Let ripe trees spread around existing jobs without moving those targets.
    for (int i = 0; i < g->town.count; ++i) {
        Object o = g->town.objects[i];
        if (!orchard_kind(o.kind)) continue;
        int slot = day_tree_at(&g->day,(Cell){o.x,o.y});
        if (slot < 0 || g->day.trees[slot].kind != o.kind || g->day.trees[slot].ticks) continue;
        Vector2 p = cell_screen(g->camera,o.x,o.y);
        Vector2 crown = {p.x,object_box(g,ui->art,o,0).y};
        if (!visible_column(view,p,crown.y)) continue;
        Vector2 target = {crown.x,crown.y-r-15};
        add_marker(layout,crown,target,ACT_HARVEST_TREE,slot,tree_defs[o.kind-APPLE_TREE].food);
    }

    // Place smaller clearing bubbles last so they yield to all existing
    // pickups. Keep the same target when the timer turns into a reward.
    layout->radius = fminf(23, 15+4*z);
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        const ClearingJob *job = &g->day.clearing[i];
        SceneryHit piece;
        if (!job->kind || !scenery_piece(g,ui->art,job->cell,job->part,&piece) ||
            piece.kind != job->kind) continue;
        Rectangle box = piece.box;
        if (!CheckCollisionRecs(box,view)) continue;
        Vector2 source = {box.x + box.width*.5f, box.y + box.height*.35f};
        Vector2 target = {source.x, box.y-layout->radius-9};
        add_marker(layout,source,target,ACT_CLEAR_JOB,i,-1);
    }
}

static void trail(const Ui *ui, Vector2 source, Vector2 p, float r, Color tint)
{
    float length = hypotf(source.x-p.x,source.y-p.y);
    if (length < r+8) return;
    int dots = (int)fminf(6,1+(length-r-8)/15);
    for (int i = 0; i < dots; ++i) {
        float t = (i+.65f)/dots;
        Vector2 q = between(source,p,t*(length-r)/length);
        ui_image(ui,ui->art->ui[UI_BUBBLE],square(q,3+4*t),tint,true);
    }
}

void pickup_bubbles(Ui *ui)
{
    pickup_targets(ui,NULL);
}

int pickup_targets(Ui *ui, Rectangle bounds[PICKUP_CAPACITY])
{
    Layout layout = {.view=view_bounds()};
    place_markers(&layout,ui);
    Color tint = ui->draw ? bubble_tint(ui->game->sky_ticks) : WHITE;
    if (ui->draw)
        for (int i = 0; i < layout.count; ++i) {
            Marker m = layout.markers[i];
            trail(ui,m.source,m.center,m.radius,tint);
        }
    float time = (float)fmod(seconds(ui->game), 120*PI);
    for (int i = 0; i < layout.count; ++i) {
        Marker m = layout.markers[i];
        float r = m.radius;
        if (bounds) bounds[i] = square(m.center,r+7);
        bool hot = ui_hover_circle(ui,m.center,r+5);
        if (hot) ui->act = m.action;
        if (!ui->draw) continue;
        const FirstDay *day = &ui->game->day;
        int slot = m.action.value;
        bool clearing = m.action.type == ACT_CLEAR_JOB;
        int yield = m.action.type == ACT_HARVEST_TREE ? day->trees[slot].yield : 0;
        float phase = time*2.5f + (m.action.type == ACT_RENT ? -1-slot : slot)*1.7f;
        Vector2 p = {m.center.x,m.center.y + 2.5f*sinf(phase)};
        float size = hot ? r+3 : r;
        Color sea = ColorTint(UI_SEA,tint);
        DrawCircleV((Vector2){p.x,p.y+2},size+1,ColorAlpha(sea,.36f));
        bool full = yield ? day->kitchen.stock[m.food] > city_stock_limit(ui->game->city,day,m.food)-yield :
                            m.food >= 0 && !city_batch_fits(ui->game->city,day,m.food);
        DrawCircleV(p,size,ColorAlpha(full ? UI_HONEY : ColorTint(UI_AQUA,tint),.75f));
        DrawRing(p,size-1,size+2,0,360,48,hot ? UI_HONEY : full ? UI_CORAL : sea);
        ui_image(ui,ui->art->ui[UI_BUBBLE],square(p,size),ColorAlpha(tint,.82f),false);
        DrawRing(p,size-2,size,0,360,48,tint);
        DrawRing(p,size-7,size-4,207,250,10,tint);
        DrawCircleV((Vector2){p.x-size*.34f,p.y-size*.74f},size*.09f,tint);
        int ticks = clearing ? day->clearing[slot].ticks : 0;
        if (hot && ticks > 0) {
            int left = (ticks-1)/SIM_HZ + 1;
            const char *label = city_work_queued(ui->game->city,day,&day->clearing[slot].ticks) ?
                                "Wait" : TextFormat("%d:%02d",left/60,left%60);
            Font font = ui->art->title;
            ui_text(ui,font,label,p,ui_fit(font,label,20,size*1.72f),UI_CREAM);
        } else {
            Texture2D icon = clearing ? ui->art->ui[ticks ? UI_TIMER : UI_XP] :
                             m.food < 0 ? ui->art->ui[UI_COINS] : ui->art->food[m.food];
            ui_image(ui,icon,square(p,size*.69f),tint,true);
            if (m.action.type == ACT_POLICE_RENT) {
                Vector2 badge = {p.x-size*.48f,p.y+size*.43f};
                Color trim = ColorTint(slot == OFFICER_TALL ? UI_AQUA : UI_CORAL,tint);
                DrawRing(p,size-2,size+1,0,360,48,trim);
                DrawCircleV(badge,size*.51f,trim);
                DrawCircleV(badge,size*.44f,sea);
                ui_image(ui,ui->art->people[slot],square(badge,size*.38f),tint,true);
            }
            if (yield) {
                Vector2 count = {p.x+size*.46f,p.y+size*.46f};
                DrawCircleV(count,10,UI_SEA);
                ui_text(ui,ui->art->title,TextFormat("%d",yield),count,18,UI_CREAM);
            }
        }
        Vector2 shine = {p.x+size*.63f,p.y-size*.69f};
        if (full) {
            DrawCircleV(shine,11,UI_SEA);
            ui_text(ui,ui->art->title,"!",shine,21,UI_HONEY);
        } else sparkle(shine,hot ? 11 : 3+6*powf(fmaxf(0,cosf(phase)),6),tint);
    }
    return layout.count;
}

static void begin(Game *g, Vector2 origin, int food, Payout paid)
{
    Pickups *fx = &g->pickups;
    fx->bursts[fx->next] = (PickupBurst){origin, seconds(g), food, paid.coins, paid.xp,
                                         paid.jelly, g->panel == DESTINATION_PANEL ? g->destination.map+1 : 0};
    fx->next = (fx->next+1) % PICKUP_CAPACITY;
    if (fx->count < PICKUP_CAPACITY) ++fx->count;
}

void pickup_begin(Game *g, int food, int coins, int xp)
{
    begin(g,g->pointer,food,(Payout){coins,xp,0});
}

void pickup_reward(Game *g, Vector2 origin, Payout paid)
{
    begin(g,origin,-1,paid);
}

static void pop(const Ui *ui, Vector2 origin, float t)
{
    if (t >= 1) return;
    Color tint = bubble_tint(ui->game->sky_ticks);
    for (int i = 0; i < 12; ++i) {
        float angle = i*PI/6 + .22f;
        float d = 12 + (40 + 13*(i%3))*t*(2-t);
        Vector2 p = {origin.x+d*cosf(angle),origin.y+d*sinf(angle)-42*t*t};
        float r = (7 + i%5)*(1-t*t);
        if (i%3 == 0) sparkle(p,r,ColorTint(UI_CREAM,tint));
        else ui_image(ui,ui->art->ui[UI_BUBBLE],square(p,r),ColorAlpha(tint,1-t*t),false);
    }
}

static Vector2 arc(Vector2 from, Vector2 to, float t)
{
    Vector2 p = between(from,to,t*t*(3-2*t));
    float top = view_bounds().y;
    float height = fminf(124,.35f*(from.y+to.y-2*top));
    p.y -= fminf(height,p.y-top-32)*4*t*(1-t);
    return p;
}

static void flight(const Ui *ui, Texture2D icon, Vector2 from, Vector2 to, float age, float r)
{
    float t = age/.74f;
    if (t < 0 || t >= 1.25f) return;
    // Leave the street lighting behind as the reward reaches the HUD.
    Color tint = ColorLerp(bubble_tint(ui->game->sky_ticks),WHITE,fminf(1,t));
    for (int i = 1; i <= 7; ++i) {
        float u = t-i*.035f;
        if (u < 0 || u >= 1) continue;
        Vector2 p = arc(from,to,u);
        p.y += 8*sinf(i*4.f);
        sparkle(p,9-i,i%2 ? tint : ColorTint(UI_HONEY,tint));
    }
    if (t < 1) {
        float scale = 1+.28f*sinf(PI*t)-.42f*t*t;
        ui_image(ui,icon,square(arc(from,to,t),r*scale),tint,true);
    } else {
        float pulse = sinf((t-1)*4*PI);
        for (int i = 0; i < 5; ++i) {
            float a = i*2*PI/5;
            sparkle((Vector2){to.x+32*cosf(a),to.y+32*sinf(a)},10*pulse,UI_CREAM);
        }
    }
}

void pickup_effects(Ui *ui)
{
    const Game *g = ui->game;
    if (!ui->draw || g->mode != STORY || g->panel == PAUSE_PANEL ||
        g->panel == HELP_PANEL || g->panel == RESET_PANEL || g->panel == SOUND_PANEL) return;
    // Meal rewards have their own clock and follow the resident even when
    // the player has already panned over to serve the next wish.
    int scene = g->panel == DESTINATION_PANEL ? g->destination.map+1 : 0;
    Rectangle view = view_bounds();
    Vector2 coins = {scene ? 399+view.x : 432,view.y+60};
    Vector2 xp = {scene ? 239+view.x : 604,view.y+60};
    Vector2 jelly = {scene ? 1085-view.x : 776,view.y+60};
    Vector2 pantry = {1044-view.x,635-view.y};
    if (g->panel == PASSPORT_PANEL) jelly = (Vector2){940,495};
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!g->meals[i].left) continue;
        bool shore = lagoon_busy(&g->day,i);
        if (scene != (shore ? LAGOON+1 : 0)) continue;
        // Fit the staggered flights and the last arrival sparkle before landing.
        float age = (meal_frame(g,i) - MEAL_REWARD_TICK) * 1.08f / (MEAL_TICKS-MEAL_REWARD_TICK);
        if (age < 0) continue;
        Rectangle b = shore ? lagoon_box(g,g->destination.views[LAGOON],NULL) : resident_box(g,i);
        if (shore && !b.width) continue;
        Vector2 p = {b.x+(meal_left(g,i) ? b.width+26 : -26),b.y+b.height*.35f};
        Payout paid = g->meals[i].paid;
        pop(ui,p,age/.46f);
        if (paid.coins) flight(ui,ui->art->ui[UI_COINS],p,coins,age,23);
        if (paid.xp) flight(ui,ui->art->ui[UI_XP],p,xp,age-.14f,20);
        if (paid.jelly) flight(ui,ui->art->ui[UI_JELLY],p,jelly,age-.07f,20);
    }
    double now = seconds(g);
    for (int i = 0; i < g->pickups.count; ++i) {
        PickupBurst b = g->pickups.bursts[i];
        if (b.scene != scene) continue;
        float age = (float)(now-b.start);
        if (age < 0 || age > 1.2f) continue;
        pop(ui,b.origin,age/.46f);
        if (b.food == PANTRY_WOOD) {
            flight(ui,ui->art->ui[UI_DRIFTWOOD],b.origin,pantry,age,26);
        } else if (b.food >= 0 && b.food < FOOD_COUNT) {
            Vector2 to = wish_food(b.food) ? meal_center(g,b.food) : pantry;
            // A visible row can have negative x on a wide screen.
            if (to.y < 0) {
                Rectangle tray = tray_box();
                to = (Vector2){tray.x+tray.width/2,tray.y+28};
            }
            flight(ui,ui->art->food[b.food],b.origin,to,age,26);
        }
        if (b.coins > 0)
            flight(ui,ui->art->ui[UI_COINS],b.origin,coins,
                   age-(b.food < 0 ? 0 : .10f),23);
        if (b.xp > 0)
            flight(ui,ui->art->ui[UI_XP],b.origin,xp,age-.20f,20);
        if (b.jelly > 0)
            flight(ui,ui->art->ui[UI_JELLY],b.origin,jelly,age-.10f,20);
    }
}
