/* Map actions use the same moving anchors for painting and pointer tests. */
#include "ui/widgets.h"
#include "render/lighting.h"
#include "render/outfit_art.h"

#include <math.h>
#include <stddef.h>

// One job per resident, a trip and moment per leader, plus the outing,
// leash, two destinations, beach, school, lab and Police Station.
enum { MAX_CHOICES = 10, BUBBLE = 64, MAX_ACTIVITIES = RESIDENT_COUNT + 2*TRIP_COUNT + 8 };
static const int leaders[TRIP_COUNT] = {SPONGEBOB,PATRICK};

typedef struct { Action act; int ticks, total; bool timed; } Activity;

typedef struct {
    Rectangle busy[2*STATION_COUNT + PLOT_COUNT + CITY_PLOTS + POT_LIMIT + 5];
    // Bodies and wishes, two gift targets, rock, Gary, popup and both banners.
    Rectangle placed[PICKUP_CAPACITY + FIND_COUNT + 2*RESIDENT_COUNT + MAX_ACTIVITIES + POST_ROOFS + 7];
    Activity overflow[MAX_ACTIVITIES];
    int count, used, pickups, finds, pending;
} Layout;

static Vector2 center(Rectangle b)
{
    return (Vector2){b.x+b.width/2,b.y+b.height/2};
}

static Rectangle around(Vector2 p, float w, float h)
{
    return (Rectangle){p.x-w/2,p.y-h/2,w,h};
}

static bool clear(Rectangle box, const Rectangle *others, int count)
{
    for (int i = 0; i < count; ++i)
        if (CheckCollisionRecs(box,others[i])) return false;
    return true;
}

// Leave space for the tray, top rail and bottom controls. The pinned
// menu also stays below the message banner.
static Rectangle action_area(Rectangle view, float top)
{
    return (Rectangle){view.x+153,view.y+top,view.width-153-9,view.height-(VIEW_H-548)-top};
}

// Prefer either side of the anchor, then above and below. In a crowd,
// search outwards. Never stack two actions, even if the street is full.
static Rectangle place(const Layout *layout, Rectangle anchor, float w, float h)
{
    Rectangle view = view_bounds();
    Rectangle area = action_area(view,120);
    Vector2 p = center(anchor);
    float dx = (anchor.width+w)/2+7, dy = (anchor.height+h)/2+7;
    Vector2 offsets[] = {{dx,0},{-dx,0},{0,-dy},{0,dy}};
    Rectangle fallback = {0};
    for (int ring = 0; ring*24 < view.width; ++ring) {
        for (int i = 0; i < 4; ++i) {
            for (int j = -ring; j <= ring; ++j) {
                Vector2 q = {p.x+offsets[i].x,p.y+offsets[i].y};
                if (i < 2) {
                    q.x += (i ? -24 : 24)*ring;
                    q.y += 24*j;
                } else {
                    q.x += 24*j;
                    q.y += (i == 2 ? -24 : 24)*ring;
                }
                q.x = fminf(area.x+area.width-w/2,fmaxf(area.x+w/2,q.x));
                q.y = fminf(area.y+area.height-h/2,fmaxf(area.y+h/2,q.y));
                Rectangle box = around(q,w,h);
                if (CheckCollisionRecs(box,anchor) || !clear(box,layout->placed,layout->used)) continue;
                if (!fallback.width) fallback = box;
                if (clear(box,layout->busy,layout->count)) return box;
            }
        }
        // Distant bubbles lose their connection to the resident. Keep the
        // search local when the map has pickups and use the HUD for overflow.
        if (ring >= 6 && (fallback.width || layout->pickups)) break;
    }
    return fallback;
}

static Rectangle building(const Game *g, int lot)
{
    int kind = lot < 0 ? KRUSTY_KRAB : lot_kinds[lot];
    Cell c = lot < 0 ? g->day.opening[0] : g->day.lots[lot];
    int index = lot < 0 ? 0 : day_lot_index(&g->day,lot);
    Footprint f = index >= 0 ? town_footprint(&g->town,footprints,index) : footprints[kind];
    Vector2 p = cell_screen(g->camera,c.x+(f.w-1)*.5f,c.y+(f.h-1)*.5f);
    float z = zoom_scale(g->camera.zoom);
    if (kind == BOATING_SCHOOL && index >= 0) {
        float s = z*f.w/CAMPUS_SIZE;
        return (Rectangle){p.x-161*s,p.y-159*s,322*s,236*s};
    }
    float height = kind == PINEAPPLE ? 151 : kind == KRUSTY_KRAB ? 107 : kind == GYM ? 119 :
                   kind == CHUMINATOR ? 96 : kind == CHUM_BUCKET ? 163 :
                   kind == WORKSHOP ? 129 : kind == POLICE_STATION ? 138 :
                   kind == MUSEUM ? 177 : kind == JAIL ? 144 : kind == PUFF_HOME ? 108 : kind == TICKI_SIGN ? 99 :
                   kind == ROCK_HOME ? 77 : kind == CINEMA ? 126 : kind == ROCKET ? 143 :
                   kind == JELLY_STAND ? 108 : kind == SALTY_SPITOON ? 158 :
                   kind == BAKERY ? 114 : kind == MARKET ? 180 :
                   kind == FLOWER_SHOP ? 119 : kind == PERFUME_SHOP ? 168 :
                   kind == JUICE_BAR ? 128 : kind == KELPSHAKE ? 199 : kind == ICE_CREAM ? 93 : 72;
    if (kind == ROCK_HOME && g->day.work[PATRICK].phase == WORK_OUTSIDE)
        height += 86; // Entire lift arc, so controls don't move between reps.
    return (Rectangle){p.x-z*catalog[kind].width/2,p.y-height*z,z*catalog[kind].width,height*z};
}

// Keep production entrances and the space above active counters available.
// Actual pickup centers can fan out further when the town is crowded.
static void reserve_stations(Layout *layout, const Game *g)
{
    float top = view_bounds().y;
    static const int lots[STATION_COUNT] = {
        [GRILL] = -1, [OVEN] = BAKERY_LOT, [HOME_KITCHEN] = PINEAPPLE_LOT,
        [FRUIT] = MARKET_LOT, [JUICER] = JUICE_LOT, [CHUM_MILL] = CHUMINATOR_LOT,
        [CHUM_GRILL] = CHUM_LOT, [SHAKE_BAR] = KELPSHAKE_LOT, [FREEZER] = ICE_CREAM_LOT,
        [FLORIST] = FLOWER_LOT, [PERFUMERY] = PERFUME_LOT
    };
    bool ready[STATION_COUNT] = {0};
    ready[HOME_KITCHEN] = !g->day.rent;
    for (int i = 0; i < JOB_COUNT; ++i) {
        Job job = g->day.kitchen.jobs[i];
        if (job.food >= 0 && !job.ticks) ready[job_station(i)] = true;
    }
    for (int i = GRILL; i < STATION_COUNT; ++i) {
        if (i == POTS) continue;
        if (i != GRILL && !day_built(&g->day,lots[i])) continue;
        Rectangle b = building(g,lots[i]);
        layout->busy[layout->count++] = around(center(b),48,48);
        if (ready[i]) {
            float y = fminf(530-top,fmaxf(top+198,b.y-44));
            layout->busy[layout->count++] = around((Vector2){center(b).x,y},216,90);
        }
    }
    if (day_built(&g->day,FIELDS_LOT))
        layout->busy[layout->count++] = building(g,FIELDS_LOT);
    if (day_built(&g->day,TICKI_LOT))
        layout->busy[layout->count++] = building(g,TICKI_LOT);
    if (day_built(&g->day,WORKSHOP_LOT)) {
        Rectangle b = building(g,WORKSHOP_LOT);
        layout->busy[layout->count++] = around(center(b),48,48);
        if (!day_rent_left(&g->day,BOT_RED)) {
            float y = fminf(530-top,fmaxf(top+155,b.y-44));
            layout->busy[layout->count++] = around((Vector2){center(b).x,y},84,84);
        }
    }
    if (g->day.work[KEVIN].phase == WORK_OUTSIDE) {
        // Keep the whole yard in view while he sells. It narrows towards the front.
        Rectangle yard = building(g,KEVIN_LOT);
        float z = zoom_scale(g->camera.zoom);
        layout->busy[layout->count++] = yard;
        layout->busy[layout->count++] =
            (Rectangle){yard.x+28*z,yard.y+yard.height,yard.width-56*z,64*z};
    }
    if (day_built(&g->day,REG_LOT)) // The doorman's timer stays off the swing doors and the board.
        layout->busy[layout->count++] = building(g,REG_LOT);
    if (ready[POTS]) {
        int pots = day_slots(&g->day,POTS);
        for (int i = 0; i < pots; ++i) {
            Job job = g->day.kitchen.jobs[job_slot(POTS,i)];
            if (job.food < 0 || job.ticks) continue;
            Cell c = g->day.lots[pot_lot(i)];
            Vector2 p = cell_screen(g->camera,c.x,c.y);
            p.y -= 28+76*zoom_scale(g->camera.zoom);
            layout->busy[layout->count++] = around(p,112,92);
        }
    }
    if (ready[FARM]) {
        int plot = 0;
        for (int i = 0; i < g->town.count && plot < PLOT_COUNT+CITY_PLOTS; ++i) {
            Object o = g->town.objects[i];
            if (o.kind != GARDEN) continue;
            Job job = g->day.kitchen.jobs[job_slot(FARM,plot++)];
            if (job.food < 0 || job.ticks) continue;
            Vector2 p = cell_screen(g->camera,o.x,o.y);
            p.y -= 64;
            layout->busy[layout->count++] = around(p,136,100);
        }
    }
}

static Rectangle performance_box(const Game *g, int who)
{
    Rectangle b = resident_shape(g,who,resident_box(g,who));
    if (who == SPONGEBOB && g->day.leash.kind == LEASH_JELLY && g->day.leash.ticks) {
        // Leave the full arc clear so the timer stays still through tugs and turns.
        float z = zoom_scale(g->camera.zoom);
        b = (Rectangle){center(b).x-124*z,b.y+b.height-188*z,248*z,188*z};
    } else if ((who == SANDY || who == SPONGEBOB) && g->day.work[SANDY].phase == WORK_SPAR) {
        // Reserve the full reach of both fighters through the entire pose cycle.
        float z = zoom_scale(g->camera.zoom);
        b.x -= 18*z;
        b.width += 36*z;
        b.y -= 16*z;
        b.height += 20*z;
    } else if (is_bot(who) && g->day.work[who].phase == WORK_OUTSIDE) {
        float reach = 20*zoom_scale(g->camera.zoom);
        b.x -= reach;
        b.width += 2*reach;
    } else if (day_job(&g->day,who).phase == WORK_OUTSIDE || (who == SQUIDWARD && g->clarinet_left)) {
        float reach = (who == SQUIDWARD ? 27 : who == REG ? 22 : who == SQUILLIAM ? 21 : who == DAVE ? 18 :
                       who == JUDY || who == SANDY || who == PLANKTON ? 14 : 0)
                      *zoom_scale(g->camera.zoom);
        if (g->walkers[who].left) b.x -= reach;
        b.width += reach;
    }
    return b;
}

static Rectangle resident_anchor(const Game *g, int who)
{
    // Bill and Lenny collect their rewards outside the Krusty Krab.
    if (!resident_available(g,who))
        return building(g,(who == BILL || who == LENNY) && g->walkers[who].venue ? -1 : day_home_lot(who));
    Rectangle wish = wish_box(g,who);
    if (day_hungry(&g->day,who) && CheckCollisionRecs(wish,view_bounds())) return wish;
    return performance_box(g,who);
}

static void sparkle(Vector2 p, float r, Color tint)
{
    Vector2 tips[] = {{0,-r},{-.7f*r,0},{0,r},{.7f*r,0}};
    for (int i = 0; i < 4; ++i) {
        Vector2 a = tips[i], b = tips[(i+1)%4];
        Vector2 notch = {p.x+.18f*(a.x+b.x),p.y+.18f*(a.y+b.y)};
        DrawTriangle(p,(Vector2){p.x+a.x,p.y+a.y},notch,tint);
        DrawTriangle(p,notch,(Vector2){p.x+b.x,p.y+b.y},tint);
    }
}

// On the HUD there's no nearby resident to identify a reward. Frame the
// face instead of shrinking the whole standing figure to a few pixels.
static void reward_portrait(const Ui *ui, int who, Vector2 p, float r, Color tint)
{
    Texture2D t = ui_person(ui,who);
    if (!t.width || !t.height) return;
    Rectangle src = {0,0,t.width,t.height};
    if (t.height > t.width) {
        src.height *= .48f;
        if (who == KRABS) src = (Rectangle){30,32,76,115}; // Eyes and smile at half size.
        if (who == SPONGEBOB) src.height = 157;
        if (who == SQUIDWARD || who == SQUILLIAM) src.height = 96;
        if (who == SANDY) src = (Rectangle){58,0,96,121}; // Padded helmet pose.
        if (who == PLANKTON) src = (Rectangle){25,88,82,125};
        if (who == PATRICK) src = (Rectangle){28,0,94,123};
    }
    Rectangle dressed = picture_face(&ui->game->day,who);
    if (dressed.width) src = dressed;
    float k = 1.53f*r/fmaxf(src.width,src.height);
    Rectangle dest = around((Vector2){p.x-.09f*r,p.y-.04f*r},k*src.width,k*src.height);
    DrawCircleV(p,.88f*r,UI_SEA);
    DrawTexturePro(t,src,dest,(Vector2){0},0,tint);
}

static void reward_at(Ui *ui, Rectangle box, Action act, bool detached)
{
    Vector2 p = center(box);
    bool hot = ui_hover_circle(ui,p,box.width/2 - (detached ? 1 : 0));
    if (hot) ui->act = act;
    if (!ui->draw) return;

    const Game *g = ui->game;
    bool moment = act.type == ACT_MOMENT_CLAIM;
    bool bonus = moment && (g->day.moments & (1 << (act.value+MOMENT_BONUS_SHIFT)));
    UiImage icon = moment ? UI_XP : UI_JELLY;
    if (act.type == ACT_BEACH_PANEL || act.type == ACT_CLASS_CLAIM || act.type == ACT_LAB_PANEL ||
        act.type == ACT_LEASH_CLAIM || act.type == ACT_OUTING_CLAIM || act.type == ACT_MUSEUM_CLAIM ||
        act.type == ACT_ALLOWANCE_CLAIM || act.type == ACT_CRITIC_CLAIM)
        icon = UI_COINS;
    if (act.type == ACT_WORK_CLAIM) {
        Payout paid = act.value == DAVE && g->day.movie ? movie_reward() :
                      day_job(&g->day,act.value).phase == WORK_SPAR_READY ?
                      spar_reward() : work_reward(act.value);
        icon = paid.coins ? UI_COINS : paid.jelly ? UI_JELLY : UI_XP;
    }
    // The outfit tells whose reward it is, on the map and in the HUD.
    const OutfitJobDef *job = act.type == ACT_OUTFIT_JOB_CLAIM ? &outfit_job_defs[act.value] : NULL;
    if (job) icon = UI_COINS;
    float phase = (float)fmod((g->clock.ticks+g->clock.remainder)*2.5/SIM_HZ,2*PI)
                  + act.value + act.type*1.7f;
    float scale = box.width/BUBBLE;
    float r = (hot ? 29 : 26)*scale;
    if (!detached) p.y += 2.5f*scale*sinf(phase);
    Color tint = bubble_tint(g->sky_ticks), sea = ColorTint(UI_SEA,tint);
    DrawCircleV((Vector2){p.x,p.y+3*scale},r+scale,ColorAlpha(sea,.36f));
    DrawCircleV(p,r,ColorAlpha(ColorTint(UI_AQUA,tint),.8f));
    DrawRing(p,r-scale,r+2*scale,0,360,48,hot ? UI_HONEY : sea);
    ui_image(ui,ui->art->ui[UI_BUBBLE],around(p,2*r,2*r),ColorAlpha(tint,.82f),false);
    DrawRing(p,r-2*scale,r,0,360,48,tint);
    DrawRing(p,r-7*scale,r-4*scale,207,250,10,tint);
    bool tuxedo = act.type == ACT_TUXEDO_CLAIM;
    Texture2D prize = act.type == ACT_STASH_CLAIM ? ui->art->food[SEA_SALT] :
                      act.type == ACT_COOKOFF_CLAIM ? ui->art->food[BURGER] : ui->art->ui[icon];
    bool portrait = detached && (act.type == ACT_WORK_CLAIM || act.type == ACT_FISH_CLAIM ||
                                 act.type == ACT_MOMENT_CLAIM || act.type == ACT_CRITIC_CLAIM);
    if (portrait) reward_portrait(ui,act.value,p,r,tint);
    else if (tuxedo || job) {
        int outfit = job ? job->outfit : OUTFIT_TUXEDO;
        DrawCircleV(p,.88f*r,UI_SEA);
        outfit_icon(ui,outfit_defs[outfit].who,outfit,around(p,r*1.3f,r*1.5f),tint);
        portrait = job != NULL; // With the coins as a badge.
    }
    else ui_image(ui,prize,around(p,r*1.4f,r*1.4f),tint,true);
    if (!tuxedo && (portrait || bonus || icon != UI_XP)) {
        UiImage extra = bonus ? UI_JELLY : UI_XP;
        Vector2 badge = {p.x+14*scale,p.y+12*scale};
        if (portrait) {
            badge.y += 3*scale;
            DrawCircleV(badge,12*scale,sea);
        }
        ui_image(ui,portrait && !bonus ? prize : ui->art->ui[extra],around(badge,22*scale,22*scale),tint,true);
    }
    if (act.type == ACT_COOKOFF_CLAIM) {
        Vector2 badge = {p.x-15*scale,p.y+14*scale};
        DrawCircleV(badge,14*scale,sea);
        ui_text(ui,ui->art->title,TextFormat("x%d",CONTEST_PATTIES),badge,19*scale,UI_HONEY);
    } else if (act.type == ACT_MUSEUM_CLAIM || act.type == ACT_ALLOWANCE_CLAIM) {
        int who = act.type == ACT_MUSEUM_CLAIM ? JUDY : PEARL;
        ui_image(ui,ui->art->people[who],around((Vector2){p.x-16*scale,p.y+5*scale},35*scale,42*scale),tint,true);
    } else if (act.type == ACT_OUTING_CLAIM) {
        outing_portraits(ui,(Vector2){p.x-14*scale,p.y+12*scale},24*scale,tint);
    } else if (act.type == ACT_LEASH_CLAIM) {
        leash_portrait(ui,act.value,(Vector2){p.x-15*scale,p.y+12*scale},24*scale,tint);
    } else if (!detached && act.type == ACT_WORK_CLAIM && is_officer(act.value)) {
        Vector2 badge = {p.x-14,p.y+12};
        DrawCircleV(badge,12,sea);
        ui_image(ui,ui->art->people[act.value],around(badge,21,21),tint,true);
    }
    sparkle((Vector2){p.x+.64f*r,p.y-.7f*r},scale*(hot ? 11 : 3+6*powf(fmaxf(0,cosf(phase)),6)),tint);
}

static void timer_at(Ui *ui, Rectangle box, Action act, int ticks, int total)
{
    float scale = fminf(1,box.width/114);
    Vector2 p = center(box);
    Rectangle pill = around(p,106*scale,44*scale);
    bool hot = ui_hover(ui,box);
    if (hot) ui->act = act;
    if (!ui->draw) return;

    Color accent = act.type == ACT_WORK_PANEL || act.type == ACT_MOVIE_PANEL ||
                   act.type == ACT_STASH_PANEL || act.type == ACT_CRITIC_PANEL ||
                   act.type == ACT_TUXEDO_PANEL || act.type == ACT_OUTFIT_JOB ? UI_HONEY : UI_AQUA;
    DrawRectangleRounded(pill,1,12,UI_SEA);
    DrawRectangleRoundedLinesEx(pill,1,12,(hot ? 4 : 2)*scale,hot ? WHITE : accent);
    Vector2 portrait = {p.x-31*scale,p.y};
    if (act.type == ACT_OUTING_PANEL) outing_portraits(ui,portrait,32*scale,WHITE);
    else if (act.type == ACT_LEASH_PANEL) leash_portrait(ui,act.value,portrait,33*scale,WHITE);
    else if (act.type == ACT_OUTFIT_JOB) {
        int outfit = outfit_job_defs[act.value].outfit;
        outfit_icon(ui,outfit_defs[outfit].who,outfit,around(portrait,34*scale,36*scale),WHITE);
    } else if (act.type == ACT_ALLOWANCE) ui_image(ui,ui->art->people[PEARL],around(portrait,34*scale,34*scale),WHITE,false);
    else {
        int who = act.type == ACT_SCHOOL_PANEL ? PUFF : act.value;
        int width = who == KEVIN ? 11 : who == BILL || who == LENNY ? 13 : who == SQUILLIAM ? 16 :
                    who == GENE || is_household(who) ? 18 : who == REG ? 20 : 29;
        ui_figure(ui,who,around(portrait,width*scale,36*scale),WHITE);
    }
    // The guest stroll, sign crossings and Squidward's recording run in real time.
    bool live = act.type == ACT_LAGOON_PANEL || (act.type == ACT_TIKI_PANEL &&
                (act.value == SQUIDWARD || ui->game->day.tiki.phase != TIKI_SING));
    const IndoorJob *work = ui->game->day.work;
    bool waiting = (act.type == ACT_COOKOFF &&
                    (work[SPONGEBOB].phase == WORK_INSIDE || work[NEPTUNE].phase == WORK_INSIDE)) ||
                   (act.type == ACT_ALLOWANCE &&
                    (work[KRABS].phase == WORK_INSIDE || work[PEARL].phase == WORK_INSIDE));
    const char *label = total ? ui_countdown(live ? ticks : ui_job_eta(ui->game,ticks)) :
                         waiting ? "Waiting" :
                        act.type == ACT_CRITIC_PANEL && !critic_walking(&ui->game->day,GENE) ?
                        ui->game->day.critic.phase == CRITIC_LOOKING ? "Looking" : "Writing" :
                        act.type != ACT_TIKI_PANEL ? "Walking" :
                        ui->game->day.tiki.phase == TIKI_READY ? "Ready" : "Visit";
    Font f = ui->art->title;
    ui_text(ui,f,label,(Vector2){p.x+14*scale,p.y-(total ? 4*scale : 0)},ui_fit(f,label,23*scale,58*scale),UI_CREAM);
    if (total) {
        Rectangle bar = {p.x-13*scale,p.y+9*scale,54*scale,5*scale};
        DrawRectangleRounded(bar,1,8,ColorAlpha(WHITE,.35f));
        bar.width *= 1-ticks/(float)total;
        if (bar.width > 0) DrawRectangleRounded(bar,1,8,accent);
    }
}

static void activity(Ui *ui, Layout *layout, Rectangle anchor, Activity item)
{
    if (!CheckCollisionRecs(anchor,view_bounds())) return;
    Rectangle box = place(layout,anchor,item.timed ? 114 : BUBBLE,item.timed ? 52 : BUBBLE);
    if (!box.width) {
        layout->overflow[layout->pending++] = item;
        return;
    }
    layout->placed[layout->used++] = box;
    if (item.timed) timer_at(ui,box,item.act,item.ticks,item.total);
    else reward_at(ui,box,item.act,false);
}

static void reward(Ui *ui, Layout *layout, Rectangle anchor, Action act)
{
    activity(ui,layout,anchor,(Activity){.act=act});
}

static void timer(Ui *ui, Layout *layout, Rectangle anchor, Action act, int ticks, int total)
{
    activity(ui,layout,anchor,(Activity){act,ticks,total,true});
}

// Keep the map grid fixed as pedestrians move. Only displaced controls use
// the bottom HUD gap. Timers span two cells so the countdown stays legible.
static void overflow_activities(Ui *ui, const Layout *layout)
{
    int count = layout->pending;
    if (!count) return;
    Rectangle view = view_bounds();
    float top = 572-view.y, bottom = VIEW_H-8-view.y;
    if (ui->game->discovery_ticks > 0) {
        Rectangle board = discovery_box(false);
        top = fmaxf(top,board.y+board.height+5);
    }
    float left = 520+view.x, right = 753-view.x;
    Rectangle slots[MAX_ACTIVITIES];
    int cells = count;
    for (int i = 0; i < count; ++i) cells += layout->overflow[i].timed;
    for (int size = BUBBLE; size > 0; --size) {
        int cols = (right-left)/size, rows = (bottom-top)/size;
        if (cols*rows < cells) continue;
        // Center the group. Try a wider row around ground finds before
        // reducing the size. Walkers can pass behind the HUD as usual.
        for (int width = cells < cols ? cells : cols; width <= cols; ++width) {
            int n = 0;
            for (int row = 0; row < rows && n < count; ++row) {
                float y = (top+bottom+(2*row+1-rows)*size)/2;
                int first = n, used = 0;
                for (int col = 0; col < width && n < count; ++col) {
                    int span = layout->overflow[n].timed ? 2 : 1;
                    if (col+span > width) break;
                    // Reverse alternate rows so removing a worker doesn't
                    // send the next one across the entire strip.
                    int dx = (2*col+span-width)*size;
                    float x = (left+right+(row%2 ? -dx : dx))/2;
                    Rectangle box = around((Vector2){x,y},span*size,size);
                    if (!clear(box,layout->placed+layout->pickups,layout->finds)) continue;
                    slots[n++] = box;
                    used += span;
                    col += span-1;
                }
                if (used && used < width) {
                    // Center a short row, keeping any gaps made for finds.
                    Rectangle a = slots[first], b = slots[n-1];
                    float shift = (left+right-fminf(a.x,b.x)-fmaxf(a.x+a.width,b.x+b.width))/2;
                    for (int i = first; i < n; ++i) {
                        Rectangle box = slots[i];
                        box.x += shift;
                        if (!clear(box,layout->placed+layout->pickups,layout->finds)) {
                            shift = 0;
                            break;
                        }
                    }
                    for (int i = first; i < n; ++i) slots[i].x += shift;
                }
            }
            if (n != count) continue;
            for (int i = 0; i < count; ++i) {
                Activity a = layout->overflow[i];
                if (a.timed) timer_at(ui,slots[i],a.act,a.ticks,a.total);
                else reward_at(ui,slots[i],a.act,true);
            }
            return;
        }
    }
}

typedef struct { const char *label; Action act; } Choice;

static Texture2D choice_icon(const Ui *ui, Action act)
{
    const Art *art = ui->art;
    if (act.type == ACT_MUSEUM) return art->objects[MUSEUM];
    if (act.type == ACT_COOKOFF) return art->food[BURGER];
    if (act.type == ACT_ALLOWANCE) return ui_person(ui,act.value == KRABS ? PEARL : KRABS);
    if (act.type == ACT_BEACH_PANEL) return art->objects[GOO_SIGN];
    if (act.type == ACT_SCHOOL_PANEL) return art->objects[lot_kinds[school_lot(act.value)]];
    if (act.type == ACT_FIND) return art->objects[act.value];
    if (act.type == ACT_BRANCH_FIND) {
        const CityBranch *b = city_branch(ui->game->city,(size_t)act.value);
        return b ? art->objects[chain_kind(b->station)] : (Texture2D){0};
    }
    if (act.type == ACT_FISH_PANEL) return art->ui[UI_NET];
    if (act.type == ACT_FIELDS) return art->objects[FIELDS_SIGN];
    if (act.type == ACT_MOVIE_PANEL) return art->objects[CINEMA];
    if (act.type == ACT_STASH_PANEL) return art->food[SEA_SALT];
    if (act.type == ACT_CRITIC_PANEL) return art->ui[UI_CLIPBOARD];
    if (act.type == ACT_KAREN || act.type == ACT_LAB_PANEL) return art->ui[UI_KAREN];
    if (act.type == ACT_WORKSHOP) return art->objects[WORKSHOP];
    if (act.type == ACT_POLICE) return art->objects[POLICE_STATION];
    if (is_bot(act.value) || is_officer(act.value)) return art->people[act.value];
    switch (act.value) {
    case KRABS: return art->ui[UI_COINS];
    case SPONGEBOB: return art->ui[UI_JELLY];
    case DAVE: return art->objects[SIGN];
    case PATRICK: return art->lifted_rock;
    case SQUIDWARD: return art->ui[UI_CLARINET];
    case SANDY: return art->expressions[SANDY][FACE_CURIOUS-1];
    case JUDY: return art->food[BUN];
    case HARRY: return art->expressions[HARRY][FACE_ANNOYED-1];
    case PLANKTON: return art->objects[CHUM_BUCKET];
    case LARRY: return art->objects[GYM];
    case PUFF: return art->objects[PUFF_HOME];
    case GENE: return art->objects[CINEMA];
    case MAN_RAY: return art->objects[JAIL];
    case FRANK: return art->objects[FRANK_HOME];
    case MARTHA: return art->objects[MARTHA_HOME];
    case TOMMY: return art->objects[TOMMY_HOME];
    case BILL: return art->food[BURGER];
    case SQUILLIAM: return art->mirror;
    case REG: return art->objects[SALTY_SPITOON];
    case JOHN: return art->objects[JOHN_HOME];
    case SUSIE: return art->objects[SUSIE_HOME];
    case TYLER: return art->objects[TYLER_HOME];
    case SOPHIE: return art->objects[SOPHIE_HOME];
    case LENNY: return art->food[BURGER];
    case BOB: return art->objects[BOB_HOME];
    default: return art->ui[UI_XP];
    }
}

// Kevin's whole yard is too wide for a row. Show the table with his tubes.
static void ointment_icon(const Ui *ui, Vector2 p, float size)
{
    Texture2D stand = ui->art->objects[JELLY_STAND];
    float x = stand.width/578.f, y = stand.height/438.f;
    DrawTexturePro(stand,(Rectangle){112*x,222*y,94*x,124*y},around(p,size*94/124,size),
                   (Vector2){0},0,WHITE);
}

static int choices_for(const Game *g, Choice choices[MAX_CHOICES])
{
    int who = g->focus_who;
    int count = 0;
    if ((who == SPONGEBOB || who == PATRICK) && day_present(&g->day,PATRICK) &&
        day_present(&g->day,SQUIDWARD)) {
        bool fields = day_built(&g->day,FIELDS_LOT);
        choices[count++] = (Choice){fields ? "Town fishing" : "Jellyfishing",{ACT_FISH_PANEL,who}};
        if (fields) choices[count++] = (Choice){"Jellyfish Fields",{ACT_FIELDS,who}};
    }
    if (who == PATRICK && g->day.builder) {
        int site = g->day.builder;
        if (site >= -LOT_COUNT && site <= LOT_COUNT) {
            int lot = (site > 0 ? site : -site)-1;
            choices[count++] = (Choice){"Find work site",{ACT_FIND,lot_kinds[lot]}};
        } else {
            const CityBranch *b = city_numbered(g->city,branch_builder_station(site),branch_builder_number(site));
            if (b && b->construction)
                choices[count++] = (Choice){"Find work site",{ACT_BRANCH_FIND,(int)(b-city_branch(g->city,0))}};
        }
    } else if (who != NEPTUNE && who != PEARL && day_work_unlocked(&g->day,who))
        choices[count++] = (Choice){work_name(who),{ACT_WORK_PANEL,who}};
    if (who == GENE && day_work_unlocked(&g->day,GENE))
        choices[count++] = (Choice){CRITIC_TASK,{ACT_CRITIC_PANEL,GENE}};
    if ((who == PEARL || who == KRABS) && day_present(&g->day,PEARL) && !g->day.pearl_line)
        choices[count++] = (Choice){"Weekly allowance",{ACT_ALLOWANCE,who}};
    if ((who == JUDY || who == NEPTUNE) && day_built(&g->day,MUSEUM_LOT))
        choices[count++] = (Choice){who == JUDY ? "Museum visit" : "Fry Cook Museum",{ACT_MUSEUM,who}};
    if ((who == SPONGEBOB || who == NEPTUNE) && day_present(&g->day,NEPTUNE))
        choices[count++] = (Choice){"Grill contest",{ACT_COOKOFF,NEPTUNE}};
    if (who == DAVE && day_built(&g->day,CINEMA_LOT))
        choices[count++] = (Choice){"Popcorn outing",{ACT_MOVIE_PANEL,DAVE}};
    if (who == PATRICK && !g->day.builder && day_built(&g->day,ICE_CREAM_LOT))
        choices[count++] = (Choice){"Secret ice cream",{ACT_STASH_PANEL,PATRICK}};
    if (who == PLANKTON && day_built(&g->day,CHUM_LOT))
        choices[count++] = (Choice){"Talk to Karen",{ACT_KAREN,PLANKTON}};
    if (who == PEARL && day_built(&g->day,ANCHOR_LOT))
        choices[count++] = (Choice){"Anchor House",{ACT_FIND,ANCHOR_HOME}};
    if (who == GENE && day_built(&g->day,CINEMA_LOT))
        choices[count++] = (Choice){"Reef Cinema",{ACT_FIND,CINEMA}};
    if (who == MAN_RAY && day_built(&g->day,JAIL_LOT))
        choices[count++] = (Choice){"Find Jail",{ACT_FIND,JAIL}};
    if (who == PLANKTON)
        choices[count++] = (Choice){"Karen's lab",{ACT_LAB_PANEL,PLANKTON}};
    if (is_bot(who))
        choices[count++] = (Choice){"Workshop",{ACT_WORKSHOP,0}};
    if (is_officer(who))
        choices[count++] = (Choice){"Police Station",{ACT_POLICE,0}};
    if (g->day.larry_met && (who == LARRY || (who == SANDY && day_present(&g->day,LARRY))))
        choices[count++] = (Choice){"Goo Lagoon",{ACT_BEACH_PANEL,who}};
    if (who == SPONGEBOB && day_present(&g->day,SANDY))
        choices[count++] = (Choice){"Karate with Sandy",{ACT_SPAR_PANEL,SANDY}};
    if (day_present(&g->day,PUFF) && (who == PUFF || who == SPONGEBOB || who == SQUIDWARD)) {
        int kind = who == SQUIDWARD ? COMPLAINT : DRIVING;
        choices[count++] = (Choice){who == PUFF ? "School activities" : school_name(kind),{ACT_SCHOOL_PANEL,kind}};
    }
    if (who == SQUIDWARD && day_tuxedo_offered(&g->day))
        choices[count++] = (Choice){"Look for Old Tuxedo",{ACT_TUXEDO_PANEL,SQUIDWARD}};
    if (who == SPONGEBOB)
        for (int kind = LEASH_GARY; kind < LEASH_COUNT; ++kind)
            if (day_leash_unlocked(&g->day,kind))
                choices[count++] = (Choice){leash_title(kind),{ACT_LEASH_PANEL,kind}};
    if (count < MAX_CHOICES && (who == SPONGEBOB || who == PATRICK) && day_present(&g->day,PATRICK))
        choices[count++] = (Choice){"Movie or Mars",{ACT_OUTING_PANEL,0}};
    int list[OUTFIT_COUNT];
    if (count < MAX_CHOICES && outfits_shown(&g->day,who,list))
        choices[count++] = (Choice){"Outfits",{ACT_OUTFITS,who}};
    return count;
}

static int row_height(int count)
{
    // Fit even the full SpongeBob menu between the banner and bottom controls.
    return count == MAX_CHOICES ? 33 : count == 9 ? 37 : count == 8 ? 42 : count == 7 ? 48 : 54;
}

void pin_activity_popup(Game *g)
{
    Choice choices[MAX_CHOICES];
    int count = choices_for(g,choices);
    g->activity_open = count > 0;
    if (!count) return;
    // Choose a side once. A passing neighbor, a new wish or a ready
    // pickup must never move a button.
    int who = g->focus_who;
    Rectangle anchor = performance_box(g,who);
    float left = anchor.x, right = anchor.x+anchor.width, top = anchor.y;
    if (who == PATRICK && g->day.work[who].phase == WORK_OUTSIDE) {
        Rectangle rock = building(g,PATRICK_LOT);
        left = rock.x;
        right = rock.x+rock.width;
    }
    if (day_hungry(&g->day,who)) {
        Rectangle wish = wish_box(g,who);
        left = fminf(left,wish.x);
        right = fmaxf(right,wish.x+wish.width);
        top = fminf(top,wish.y);
    }
    float width = 244, height = row_height(count)*count+40;
    Rectangle area = action_area(view_bounds(),167);
    // Prefer the nearer side when a wish sits beside the actor, leaving
    // the existing pickup or countdown beside the wish within reach.
    bool prefer_left = right-center(anchor).x > center(anchor).x-left+1;
    bool on_left = right+10+width > area.x+area.width || (prefer_left && left-10-width >= area.x);
    float x = on_left ? left-10-width : right+10;
    float y = (top+anchor.y+anchor.height-height)*.5f;
    Rectangle box = {roundf(fminf(area.x+area.width-width,fmaxf(area.x,x))),
                     roundf(fminf(area.y+area.height-height,fmaxf(area.y,y))),width,height};
    // The discovery banner takes clicks after the popup. Pin short menus
    // above it and tall ones beside it, keeping every row at full height.
    Rectangle board = discovery_box(false);
    if (g->discovery_ticks > 0 && CheckCollisionRecs(box,board)) {
        if (area.y+height <= board.y-5) box.y = board.y-5-height;
        else if (left >= board.x && (right > board.x+board.width || center(anchor).x <= center(board).x)) {
            box.x = roundf(fmaxf(area.x,board.x-5-width));
            box.width = board.x-5-box.x;
        } else box.x = board.x+board.width+5;
    }
    g->activity_box = box;
}

bool ui_activity_available(const Game *g, int who)
{
    return resident_available(g,who) && !reacting(g,who) && !g->day.visits[who] &&
           !day_working(&g->day,who) && day_trip(&g->day,who) < 0;
}

static void mode_time(const Ui *ui, Vector2 p, const char *mode, int ticks, bool free)
{
    Font f = ui->art->title;
    const char *status = ticks ? ui_countdown(ticks) : free ? "ready" : "busy";
    const char *text = TextFormat("%s %s",mode,status);
    ui_text(ui,f,text,p,ui_fit(f,text,17,75),ticks ? UI_HONEY : free ? UI_KELP : UI_CREAM);
}

static bool cooldown_line(const Ui *ui, Action act, Vector2 p, int size)
{
    if (act.type == ACT_KAREN || act.type == ACT_FIND || act.type == ACT_BRANCH_FIND || act.type == ACT_BEACH_PANEL ||
        act.type == ACT_SCHOOL_PANEL || act.type == ACT_LAB_PANEL ||
        act.type == ACT_WORKSHOP || act.type == ACT_POLICE) return false;
    const Game *g = ui->game;
    const FirstDay *day = &g->day;
    if (act.type == ACT_OUTFITS) {
        // Its jobs are in the wardrobe, so the row has to mention them.
        int current = day_outfit_job(day,act.value), count = 0;
        for (int i = 0; i < OUTFIT_JOB_COUNT; ++i)
            count += outfit_defs[outfit_job_defs[i].outfit].who == act.value && day_outfit_job_open(day,i);
        if (!count && current < 0) return false;
        IndoorJob job = current < 0 ? (IndoorJob){0} : day->outfit_jobs[current];
        const char *line = job.phase == WORK_READY ? "Collect reward" : job.phase == WORK_GOING ? "On the way" :
                           job.phase ? TextFormat("%s left",ui_countdown(ui_job_eta(g,job.ticks))) :
                           TextFormat("%d %s in this outfit",count,count == 1 ? "job" : "jobs");
        ui_text(ui,ui->art->title,line,p,ui_fit(ui->art->title,line,size,151),UI_HONEY);
        return true;
    }
    if (act.type == ACT_ALLOWANCE) {
        IndoorJob job = day->work[PEARL];
        int ticks = job.phase ? job.ticks : day->cooldown[PEARL];
        if (!job.phase && !ticks) return false;
        bool inside = job.phase == WORK_INSIDE && day->work[KRABS].phase == WORK_INSIDE;
        const char *eta = ui_countdown(ui_job_eta(g,ticks));
        const char *text = job.phase == WORK_READY ? "Collect reward" :
                           !job.phase ? TextFormat("Cooldown %s",eta) : inside ? eta : "Meeting up";
        ui_text(ui,ui->art->title,text,p,size,UI_HONEY);
        return true;
    }
    if (act.type == ACT_MUSEUM || act.type == ACT_COOKOFF) {
        if (act.type == ACT_MUSEUM && act.value != JUDY) return false;
        int ticks = act.type == ACT_MUSEUM ? day->museum_cooldown : day->cooldown[NEPTUNE];
        if (!ticks) return false;
        ui_text(ui,ui->art->title,TextFormat("Cooldown %s",ui_countdown(ui_job_eta(g,ticks))),
                p,size,UI_HONEY);
        return true;
    }
    if (act.type == ACT_OUTING_PANEL) {
        const Outing *job = &day->outing;
        if (job->kind) {
            const char *line = !job->ticks ? "Collect reward" :
                               job->inside != OUTING_PAIR ? "On the way" :
                               ui_countdown(ui_job_eta(g,job->ticks));
            ui_text(ui,ui->art->title,line,p,size,UI_HONEY);
        } else {
            if (!job->cooldown[0] && !job->cooldown[1]) return false;
            bool free = ui_activity_available(g,SPONGEBOB) && ui_activity_available(g,PATRICK) &&
                        day_job(day,SPONGEBOB).phase == WORK_IDLE && day_job(day,PATRICK).phase == WORK_IDLE;
            for (int kind = MOVIE_NIGHT; kind < OUTING_COUNT; ++kind) {
                Vector2 at = {p.x+(kind == MOVIE_NIGHT ? -40 : 40),p.y};
                const char *name = kind == MOVIE_NIGHT ? "Reef" : "Mars";
                if (day_stored(day,outing_defs[kind].lot))
                    ui_text(ui,ui->art->title,"Stored",at,15,UI_CREAM);
                else if (!day_built(day,outing_defs[kind].lot))
                    ui_text(ui,ui->art->title,TextFormat("%s locked",name),at,15,UI_CREAM);
                else mode_time(ui,at,name,ui_job_eta(g,job->cooldown[kind-1]),free);
            }
        }
        return true;
    }
    if (act.type == ACT_LEASH_PANEL) {
        const LeashJob *job = &day->leash;
        bool current = job->kind == act.value;
        int ticks = current ? job->ticks : job->cooldown[act.value-1];
        if (!ticks && !current) return false;
        const char *time = ui_countdown(ui_job_eta(g,ticks));
        const char *line = !current ? TextFormat("Cooldown %s",time) :
                           ticks ? TextFormat("%s left",time) : "Collect reward";
        ui_text(ui,ui->art->title,line,p,size,UI_HONEY);
        return true;
    }
    if (act.type == ACT_TUXEDO_PANEL) {
        IndoorJob job = day->tuxedo;
        if (job.phase == WORK_IDLE) return false;
        ui_text(ui,ui->art->title,job.phase == WORK_READY ? "Collect reward" : "On the way",p,size,UI_HONEY);
        return true;
    }
    int who = act.value;
    bool fields = act.type == ACT_FIELDS;
    bool fish = act.type == ACT_FISH_PANEL || fields;
    bool spar = act.type == ACT_SPAR_PANEL;
    int ticks = act.type == ACT_MOVIE_PANEL ? day->movie_cooldown :
                act.type == ACT_STASH_PANEL ? day->stash_cooldown :
                act.type == ACT_CRITIC_PANEL ? day->critic.cooldown :
                fish ? day_fish_cooldown(day,who,false,fields) : day_work_cooldown(day,who,spar);
    ticks = ui_job_eta(g,ticks);
    if (!fish && (who != SANDY || spar)) {
        if (!ticks) return false;
        ui_text(ui,ui->art->title,TextFormat("Cooldown %s",ui_countdown(ticks)),p,size,UI_HONEY);
        return true;
    }
    int team = fish ? day_fish_cooldown(day,who,true,fields) : day_work_cooldown(day,SANDY,true);
    team = ui_job_eta(g,team);
    if (!ticks && !team) return false;
    int partner = fish && who == SPONGEBOB ? PATRICK : SPONGEBOB;
    bool solo_free = ui_activity_available(g,who) && (fish || day_job(day,who).phase == WORK_IDLE);
    bool team_free = solo_free && ui_activity_available(g,partner) &&
                     (fish || day_job(day,partner).phase == WORK_IDLE);
    mode_time(ui,(Vector2){p.x-40,p.y},"Solo",ticks,solo_free);
    mode_time(ui,(Vector2){p.x+40,p.y},fish ? "Team" : "Spar",team,team_free);
    return true;
}

static void popup(Ui *ui)
{
    const Game *g = ui->game;
    int who = g->focus_who;
    Choice choices[MAX_CHOICES];
    int count = choices_for(g,choices);
    Rectangle box = g->activity_box;
    if (ui_hover(ui,around(center(box),box.width+6,box.height+6)))
        ui->act = (Action){ACT_POPUP,who};
    if (ui->draw) {
        Rectangle shadow = box;
        shadow.y += 5;
        DrawRectangleRounded(shadow,.25f,12,ColorAlpha(BLACK,.3f));
        DrawRectangleRounded(box,.25f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(box,.25f,12,3,UI_AQUA);
        Font f = ui->art->title;
        ui_text(ui,f,resident_names[who],(Vector2){center(box).x,box.y+17},
                ui_fit(f,resident_names[who],24,box.width-24),UI_HONEY);
    }
    int step = row_height(count);
    int offset = step < 36 ? 7 : step < 40 ? 8 : 10, status_size = step < 36 ? 14 : step < 40 ? 15 : 18;
    for (int i = 0; i < count; ++i) {
        Choice c = choices[i];
        Rectangle row = {box.x+7,box.y+34+i*step,box.width-14,step-(count >= 8 ? 2 : 5)};
        bool blocked = c.act.type == ACT_WORK_PANEL &&
                       ((who == DAVE && g->day.movie) || (who == PATRICK && g->day.stash) ||
                         (who == GENE && g->day.critic.phase) ||
                         (who == JUDY && g->day.museum_visit) || contest_member(&g->day,who) ||
                         (who == SQUIDWARD && g->day.tuxedo.phase != WORK_IDLE) ||
                         day_outfit_job(&g->day,who) >= 0 ||
                         allowance_member(&g->day,who));
        bool hot = !blocked && ui_hover(ui,row);
        if (hot) ui->act = c.act;
        if (!ui->draw) continue;
        Vector2 p = center(row);
        DrawRectangleRounded(row,.5f,12,hot ? (Color){24,129,150,255} : (Color){22,87,117,255});
        DrawRectangleRoundedLinesEx(row,.5f,12,hot ? 3 : 1,hot ? WHITE : UI_AQUA);
        float icon = fminf(42,row.height-2);
        Vector2 image = {row.x+26,p.y};
        if (c.act.type == ACT_OUTING_PANEL) outing_portraits(ui,image,icon,WHITE);
        else if (c.act.type == ACT_LEASH_PANEL) leash_portrait(ui,c.act.value,image,icon,WHITE);
        else if (c.act.type == ACT_WORK_PANEL && who == KEVIN) ointment_icon(ui,image,icon);
        else if (c.act.type == ACT_TUXEDO_PANEL || c.act.type == ACT_OUTFITS)
            outfit_icon(ui,who,c.act.type == ACT_OUTFITS ? outfit_worn(&g->day,who) : OUTFIT_TUXEDO,
                        around(image,icon,row.height-2),WHITE);
        else ui_image(ui,choice_icon(ui,c.act),around(image,icon,icon),WHITE,true);
        Font f = ui->art->title;
        Vector2 line = {p.x+12,p.y+offset};
        bool timed = !blocked && cooldown_line(ui,c.act,line,status_size);
        if (blocked) {
            const char *reason = who == JUDY && judy_returned(g) ? "Claim visit reward" :
                                 who == GENE && critic_returned(g) ? "Claim the verdict" :
                                 TextFormat("%s is busy",resident_names[who]);
            ui_text(ui,f,reason,line,status_size,UI_HONEY);
            timed = true;
        }
        if (c.act.type == ACT_BRANCH_FIND) {
            const CityBranch *b = city_branch(g->city,c.act.value);
            if (b) c.label = TextFormat("Find %s %d",chain_name(b->station),b->number);
        }
        ui_text(ui,f,c.label,(Vector2){p.x+12,p.y-(timed ? offset : 0)},
                ui_fit(f,c.label,timed ? (step < 36 ? 17 : step < 40 ? 18 : 21) : 25,151),hot ? WHITE : UI_CREAM);
        if (!blocked) ui_text(ui,f,">",(Vector2){p.x+98,p.y},24,UI_HONEY);
    }
}

void activity_hud(Ui *ui)
{
    activity_hud_avoiding(ui,NULL,0);
}

// Like rent, these timers stay put when a pedestrian passes behind them.
// Reserve both orders before placing either timer, even during a meal.
static void post_timers(Ui *ui, Layout *layout)
{
    const Game *g = ui->game;
    Rectangle anchors[REG-KEVIN+1] = {0};
    layout->used += post_roofs(g,layout->placed+layout->used);
    for (int i = KEVIN; i <= REG; ++i) {
        if (!at_post(g,i) || !resident_available(g,i)) continue;
        Rectangle body = performance_box(g,i), meal = meal_cloud_box(g,i);
        layout->placed[layout->used++] = body;
        layout->placed[layout->used++] = meal_clearance(meal);
        anchors[i-KEVIN] = CheckCollisionRecs(meal,view_bounds()) ? meal : body;
    }
    for (int i = KEVIN; i <= REG; ++i) {
        if (anchors[i-KEVIN].width)
            timer(ui,layout,anchors[i-KEVIN],(Action){ACT_WORK_PANEL,i},g->day.work[i].ticks,work_duration(i));
    }
}

void activity_hud_avoiding(Ui *ui, const Rectangle *pickups, int count)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    if (g->mode != STORY || g->tool != BROWSE || g->panel != NO_PANEL ||
        g->drag_food >= 0 || g->panning) return;
    bool gift = day_police_ready(d);
    bool active = gift || g->activity_open || d->moments || d->beach.kind || d->lagoon.phase || g->lagoon_walker ||
                  d->school.kind || d->lab_ticks || d->outing.kind ||
                  d->leash.kind || d->tiki.phase != TIKI_HOME || d->trips[0].members || d->trips[1].members;
    for (int i = 0; i < RESIDENT_COUNT && !active; ++i) active = day_job(d,i).phase != WORK_IDLE;
    if (!active) return;
    Layout layout = {.pickups=count};
    for (int i = 0; i < count; ++i) layout.placed[layout.used++] = pickups[i];
    for (int i = 0; i < FIND_COUNT; ++i)
        if (d->finds.item[i].tile) layout.placed[layout.used++] = ground_find_box(g,i);
    layout.finds = layout.used-count;
    bool open = g->activity_open && g->focus_left > 0 && resident_available(g,g->focus_who);
    if (open) {
        Rectangle b = g->activity_box;
        layout.placed[layout.used++] = around(center(b),b.width+6,b.height+6);
    }
    if (g->discovery_ticks > 0) layout.placed[layout.used++] = discovery_box(false);
    // At level-up the payout moves to a second line. Leave room for it only
    // while it is visible; the map's production pickup grid stays fixed.
    bool second = g->level_ticks && g->message_time > 0 && g->message[0] && !cake_airborne(g);
    layout.placed[layout.used++] = g->level_ticks ? level_notice_box(second) :
        (Rectangle){262,view_bounds().y+110,TOAST_TEXT+2*TOAST_PAD,52};
    reserve_stations(&layout,g);
    if (d->work[PATRICK].phase == WORK_OUTSIDE)
        layout.placed[layout.used++] = building(g,PATRICK_LOT);
    post_timers(ui,&layout);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!resident_available(g,i)) {
            if (lagoon_gate(g,i) > 0) layout.placed[layout.used++] = resident_shape(g,i,resident_box(g,i));
            continue;
        }
        if (at_post(g,i)) continue;
        layout.placed[layout.used++] = performance_box(g,i);
        if (day_hungry(d,i)) layout.placed[layout.used++] = meal_cloud_box(g,i);
        if (showing_gifts(g) && (gift_target(g,i,BOUQUET) || gift_target(g,i,CAPSIZE)))
            layout.placed[layout.used++] = wish_box(g,i);
    }
    if (g->gary.visible) layout.placed[layout.used++] = gary_box(g);
    bool fishing = day_present(d,PATRICK) && day_present(d,SQUIDWARD);
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (at_post(g,who) && resident_available(g,who)) continue;
        IndoorJob job = day_job(d,who);
        if (job.phase == WORK_IDLE) continue;
        int row = day_outfit_job(d,who);
        if (row >= 0) {
            // These jobs can start before SpongeBob unlocks his dance.
            const OutfitJobDef *def = &outfit_job_defs[row];
            bool follow = def->place == JOB_WANDER || (job.phase == WORK_READY && resident_available(g,who));
            Rectangle anchor = follow ? resident_anchor(g,who) : building(g,def->place);
            if (job.phase == WORK_READY) reward(ui,&layout,anchor,(Action){ACT_OUTFIT_JOB_CLAIM,row});
            else timer(ui,&layout,anchor,(Action){ACT_OUTFIT_JOB,row},job.ticks,
                       job.phase == WORK_GOING ? 0 : def->ticks);
        } else if (!day_work_unlocked(d,who)) continue;
        else if (allowance_member(d,who)) {
            if (who == KRABS) continue;
            Rectangle grill = building(g,-1);
            bool inside = job.phase == WORK_INSIDE && d->work[KRABS].phase == WORK_INSIDE;
            if (job.phase == WORK_READY)
                reward(ui,&layout,grill,(Action){ACT_ALLOWANCE_CLAIM,PEARL});
            else timer(ui,&layout,grill,(Action){ACT_ALLOWANCE,PEARL},job.ticks,inside ? ALLOWANCE_TICKS : 0);
        } else if (contest_member(d,who)) {
            if (who == SPONGEBOB) continue;
            Rectangle grill = building(g,-1);
            bool cooking = job.phase == WORK_INSIDE && d->work[SPONGEBOB].phase == WORK_INSIDE;
            if (job.phase == WORK_READY)
                reward(ui,&layout,grill,(Action){ACT_COOKOFF_CLAIM,NEPTUNE});
            else timer(ui,&layout,grill,(Action){ACT_COOKOFF,NEPTUNE},job.ticks,cooking ? GRILL_CONTEST_TICKS : 0);
        } else if (who == JUDY && d->museum_visit) {
            if (judy_returned(g))
                reward(ui,&layout,resident_anchor(g,JUDY),(Action){ACT_MUSEUM_CLAIM,JUDY});
            else timer(ui,&layout,building(g,MUSEUM_LOT),(Action){ACT_MUSEUM,JUDY},job.ticks,
                       job.phase == WORK_INSIDE ? MUSEUM_TICKS : 0);
        } else if (who == PATRICK && d->stash) {
            Rectangle rock = building(g,PATRICK_LOT);
            if (job.phase == WORK_READY)
                reward(ui,&layout,rock,(Action){ACT_STASH_CLAIM,PATRICK});
            else timer(ui,&layout,rock,(Action){ACT_STASH_PANEL,PATRICK},
                       job.ticks,job.phase == WORK_GOING ? 0 : STASH_TICKS);
        } else if (who == SQUIDWARD && d->tuxedo.phase != WORK_IDLE) {
            Rectangle house = building(g,SQUIDWARD_LOT);
            if (job.phase == WORK_READY)
                reward(ui,&layout,house,(Action){ACT_TUXEDO_CLAIM,SQUIDWARD});
            else timer(ui,&layout,house,(Action){ACT_TUXEDO_PANEL,SQUIDWARD},
                       job.ticks,job.phase == WORK_INSIDE ? TUXEDO_TICKS : 0);
        } else if (who == GENE && d->critic.phase) {
            if (critic_returned(g))
                reward(ui,&layout,resident_anchor(g,GENE),(Action){ACT_CRITIC_CLAIM,GENE});
            else timer(ui,&layout,building(g,-1),(Action){ACT_CRITIC_PANEL,GENE},
                       job.ticks,job.phase == WORK_INSIDE ? CRITIC_TICKS : 0);
        } else if (job.phase == WORK_READY || job.phase == WORK_SPAR_READY)
            reward(ui,&layout,resident_anchor(g,who),(Action){ACT_WORK_CLAIM,who});
        else if (who == DAVE && d->movie)
            timer(ui,&layout,building(g,CINEMA_LOT),(Action){ACT_MOVIE_PANEL,DAVE},
                  job.ticks,job.phase == WORK_GOING ? 0 : MOVIE_TICKS);
        else {
            bool walking = job.phase == WORK_GOING || job.phase == WORK_SPAR_GOING;
            bool outside = job.phase == WORK_OUTSIDE || job.phase == WORK_SPAR_GOING ||
                           job.phase == WORK_SPAR;
            // Bill and Lenny go to the original Krusty Krab.
            Rectangle anchor = outside ? resident_anchor(g,who) :
                               building(g,who == BILL || who == LENNY ? -1 : day_home_lot(who));
            timer(ui,&layout,anchor,(Action){ACT_WORK_PANEL,who},
                  job.ticks,walking ? 0 : work_duration(who));
        }
    }
    for (int i = 0; i < TRIP_COUNT; ++i) {
        int who = leaders[i];
        FishingTrip t = d->trips[i];
        if (fishing && t.members) {
            if (!t.ticks) {
                int other = leaders[1-i];
                int host = !resident_available(g,who) && (t.members & (1 << other)) &&
                           resident_available(g,other) ? other : who;
                reward(ui,&layout,resident_anchor(g,host),(Action){ACT_FISH_CLAIM,who});
            } else if (t.fields)
                timer(ui,&layout,building(g,FIELDS_LOT),(Action){ACT_FIELDS,who},t.ticks,FIELDS_TICKS);
            else
                timer(ui,&layout,resident_anchor(g,who),(Action){ACT_FISH_PANEL,who},t.ticks,FISH_TICKS);
        }
        if ((d->moments & (1 << who)) && resident_available(g,who))
            reward(ui,&layout,resident_anchor(g,who),(Action){ACT_MOMENT_CLAIM,who});
    }
    if (d->outing.kind) {
        int kind = d->outing.kind;
        Rectangle anchor = building(g,outing_defs[kind].lot);
        if (d->outing.ticks)
            timer(ui,&layout,anchor,(Action){ACT_OUTING_PANEL,0},d->outing.ticks,
                  d->outing.inside == OUTING_PAIR ? outing_defs[kind].ticks : 0);
        else reward(ui,&layout,anchor,(Action){ACT_OUTING_CLAIM,kind});
    }
    if (d->leash.kind) {
        Rectangle anchor = resident_anchor(g,SPONGEBOB);
        if (d->leash.ticks)
            timer(ui,&layout,anchor,(Action){ACT_LEASH_PANEL,d->leash.kind},d->leash.ticks,LEASH_TICKS);
        else reward(ui,&layout,anchor,(Action){ACT_LEASH_CLAIM,d->leash.kind});
    }
    if (d->tiki.phase != TIKI_HOME) {
        int phase = d->tiki.phase;
        int visitor = d->tiki.visitor == SQUIDWARD ? SQUIDWARD : SPONGEBOB;
        int total = phase == TIKI_SING ? tiki_duration(visitor) :
                    phase == TIKI_ARRIVING || phase == TIKI_RETURN ? TIKI_TRAVEL : 0;
        timer(ui,&layout,building(g,TICKI_LOT),(Action){ACT_TIKI_PANEL,visitor},d->tiki.ticks,total);
    }
    if (d->lagoon.phase != LAGOON_HOME) {
        int total = d->lagoon.phase == LAGOON_STROLL ? LAGOON_TICKS : LAGOON_TRAVEL;
        timer(ui,&layout,building(g,LAGOON_LOT),(Action){ACT_LAGOON_PANEL,d->lagoon.visitor},
              d->lagoon.ticks,total);
    } else if (g->lagoon_walker)
        timer(ui,&layout,building(g,LAGOON_LOT),(Action){ACT_LAGOON_PANEL,g->lagoon_walker-1},0,0);
    if (d->beach.kind) {
        Action visit = {ACT_BEACH_PANEL,LARRY};
        Rectangle sign = building(g,LAGOON_LOT);
        if (!d->beach.ticks) reward(ui,&layout,sign,visit);
        else timer(ui,&layout,sign,visit,d->beach.ticks,
                   d->beach.travel ? 0 : d->beach.kind == CONTEST ? CONTEST_TICKS : GUARD_TICKS);
    }
    if (d->school.kind) {
        SchoolJob job = d->school;
        Rectangle anchor = building(g,school_lot(job.kind));
        if (!job.ticks) reward(ui,&layout,anchor,(Action){ACT_CLASS_CLAIM,job.kind});
        else timer(ui,&layout,anchor,(Action){ACT_SCHOOL_PANEL,job.kind},job.ticks,
                   job.travel ? 0 : school_duration(job.kind));
    }
    if (d->lab_ticks) {
        Rectangle bucket = building(g,CHUM_LOT);
        Action lab = {ACT_LAB_PANEL,PLANKTON};
        if (d->lab_ticks < 0) reward(ui,&layout,bucket,lab);
        else timer(ui,&layout,bucket,lab,d->lab_ticks,LAB_TICKS);
    }
    if (gift) reward(ui,&layout,building(g,POLICE_LOT),(Action){ACT_POLICE,0});
    overflow_activities(ui,&layout);
    if (open) popup(ui);
}
