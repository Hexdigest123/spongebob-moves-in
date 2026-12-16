/* Map actions use the same moving anchors for painting and pointer tests. */
#include "ui/widgets.h"

#include <math.h>
#include <stddef.h>

enum { MAX_CHOICES = 8, BUBBLE = 64 };
static const int leaders[TRIP_COUNT] = {SPONGEBOB,PATRICK};

typedef struct {
    Rectangle busy[2*STATION_COUNT + PLOT_COUNT + 5];
    // Body, wish and job per resident, plus the rock, popup, trips, moments and companion.
    Rectangle placed[PICKUP_CAPACITY + 3*RESIDENT_COUNT + 11 + 2*TRIP_COUNT];
    int count, used;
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

// Prefer either side of the anchor, then above and below. In a crowd,
// search outwards. Never stack two actions, even if the street is full.
static Rectangle place(const Layout *layout, Rectangle anchor, float w, float h)
{
    Vector2 p = center(anchor);
    float dx = (anchor.width+w)/2+7, dy = (anchor.height+h)/2+7;
    Vector2 offsets[] = {{dx,0},{-dx,0},{0,-dy},{0,dy}};
    Rectangle fallback = {0};
    for (int ring = 0; ring < VIEW_W/24; ++ring) {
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
                q.x = fminf(VIEW_W-9-w/2,fmaxf(153+w/2,q.x));
                q.y = fminf(548-h/2,fmaxf(120+h/2,q.y));
                Rectangle box = around(q,w,h);
                if (CheckCollisionRecs(box,anchor) || !clear(box,layout->placed,layout->used)) continue;
                if (!fallback.width) fallback = box;
                if (clear(box,layout->busy,layout->count)) return box;
            }
        }
        if (ring >= 6 && fallback.width) break;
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
                   kind == MUSEUM ? 177 : kind == PUFF_HOME ? 108 : kind == TICKI_SIGN ? 99 :
                   kind == ROCK_HOME ? 77 : kind == CINEMA ? 126 :
                   kind == BAKERY ? 114 : kind == MARKET ? 180 :
                   kind == JUICE_BAR ? 128 : kind == KELPSHAKE ? 199 : 72;
    if (kind == ROCK_HOME && g->day.work[PATRICK].phase == WORK_OUTSIDE)
        height += 86; // Entire lift arc, so controls don't move between reps.
    return (Rectangle){p.x-z*catalog[kind].width/2,p.y-height*z,z*catalog[kind].width,height*z};
}

// Keep production entrances and the space above active counters available.
// Actual pickup centers can fan out further when the town is crowded.
static void reserve_stations(Layout *layout, const Game *g)
{
    static const int lots[STATION_COUNT] = {
        [GRILL] = -1, [OVEN] = BAKERY_LOT, [HOME_KITCHEN] = PINEAPPLE_LOT,
        [FRUIT] = MARKET_LOT, [JUICER] = JUICE_LOT, [CHUM_MILL] = CHUMINATOR_LOT,
        [CHUM_GRILL] = CHUM_LOT, [SHAKE_BAR] = KELPSHAKE_LOT
    };
    bool ready[STATION_COUNT] = {0};
    ready[HOME_KITCHEN] = !g->day.rent;
    for (int i = 0; i < JOB_COUNT; ++i) {
        Job job = g->day.kitchen.jobs[i];
        if (job.food >= 0 && !job.ticks) ready[job_station(i)] = true;
    }
    for (int i = GRILL; i < STATION_COUNT; ++i) {
        if (i != GRILL && !day_built(&g->day,lots[i])) continue;
        Rectangle b = building(g,lots[i]);
        layout->busy[layout->count++] = around(center(b),48,48);
        if (ready[i]) {
            float y = fminf(530,fmaxf(198,b.y-44));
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
        if (!day_rent_left(&g->day,BOT_RED))
            layout->busy[layout->count++] = around((Vector2){center(b).x,fminf(530,fmaxf(155,b.y-44))},84,84);
    }
    if (ready[FARM]) {
        int plot = 0;
        for (int i = 0; i < g->town.count && plot < PLOT_COUNT; ++i) {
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
    Rectangle b = resident_box(g,who);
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
    } else if (g->day.work[who].phase == WORK_OUTSIDE || (who == SQUIDWARD && g->clarinet_left)) {
        float reach = (who == SQUIDWARD ? 27 : who == JUDY || who == SANDY || who == PLANKTON ? 14 : 0)
                      *zoom_scale(g->camera.zoom);
        if (g->walkers[who].left) b.x -= reach;
        b.width += reach;
    }
    return b;
}

static Rectangle resident_anchor(const Game *g, int who)
{
    if (!resident_available(g,who)) return building(g,day_home_lot(who));
    Rectangle wish = wish_box(g,who);
    if (day_hungry(&g->day,who) && wish.y+wish.height > 0) return wish;
    return performance_box(g,who);
}

static bool visible(Rectangle b)
{
    return CheckCollisionRecs(b,(Rectangle){0,0,VIEW_W,VIEW_H});
}

static void sparkle(Vector2 p, float r)
{
    Vector2 tips[] = {{0,-r},{-.7f*r,0},{0,r},{.7f*r,0}};
    for (int i = 0; i < 4; ++i) {
        Vector2 a = tips[i], b = tips[(i+1)%4];
        Vector2 notch = {p.x+.18f*(a.x+b.x),p.y+.18f*(a.y+b.y)};
        DrawTriangle(p,(Vector2){p.x+a.x,p.y+a.y},notch,WHITE);
        DrawTriangle(p,notch,(Vector2){p.x+b.x,p.y+b.y},WHITE);
    }
}

static void reward(Ui *ui, Layout *layout, Rectangle anchor, Action act)
{
    if (!visible(anchor)) return;
    Rectangle box = place(layout,anchor,BUBBLE,BUBBLE);
    if (!box.width) return;
    layout->placed[layout->used++] = box;
    Vector2 p = center(box);
    bool hot = ui_hover_circle(ui,p,BUBBLE/2);
    if (hot) ui->act = act;
    if (!ui->draw) return;

    const Game *g = ui->game;
    bool moment = act.type == ACT_MOMENT_CLAIM;
    bool bonus = moment && (g->day.moments & (1 << (act.value+MOMENT_BONUS_SHIFT)));
    UiImage icon = moment ? UI_XP : UI_JELLY;
    if (act.type == ACT_BEACH_PANEL || act.type == ACT_CLASS_CLAIM || act.type == ACT_LAB_PANEL ||
        act.type == ACT_LEASH_CLAIM)
        icon = UI_COINS;
    if (act.type == ACT_WORK_CLAIM) {
        Payout paid = act.value == DAVE && g->day.movie ? movie_reward() :
                      g->day.work[act.value].phase == WORK_SPAR_READY ?
                      spar_reward() : work_reward(act.value);
        icon = paid.coins ? UI_COINS : paid.jelly ? UI_JELLY : UI_XP;
    }
    float phase = (float)fmod((g->clock.ticks+g->clock.remainder)*2.5/SIM_HZ,2*PI)
                  + act.value + act.type*1.7f;
    float r = hot ? 29 : 26;
    p.y += 2.5f*sinf(phase);
    DrawCircleV((Vector2){p.x,p.y+3},r+1,ColorAlpha(UI_SEA,.36f));
    DrawCircleV(p,r,ColorAlpha(UI_AQUA,.8f));
    DrawRing(p,r-1,r+2,0,360,48,hot ? UI_HONEY : UI_SEA);
    ui_image(ui,ui->art->ui[UI_BUBBLE],around(p,2*r,2*r),ColorAlpha(WHITE,.82f),false);
    DrawRing(p,r-2,r,0,360,48,WHITE);
    DrawRing(p,r-7,r-4,207,250,10,WHITE);
    ui_image(ui,ui->art->ui[icon],around(p,r*1.4f,r*1.4f),WHITE,true);
    if (bonus || icon != UI_XP) {
        UiImage extra = bonus ? UI_JELLY : UI_XP;
        ui_image(ui,ui->art->ui[extra],around((Vector2){p.x+14,p.y+12},22,22),WHITE,true);
    }
    if (act.type == ACT_LEASH_CLAIM) {
        leash_portrait(ui,act.value,(Vector2){p.x-15,p.y+12},24);
    } else if (act.type == ACT_WORK_CLAIM && is_officer(act.value)) {
        Vector2 badge = {p.x-14,p.y+12};
        DrawCircleV(badge,12,UI_SEA);
        ui_image(ui,ui->art->people[act.value],around(badge,21,21),WHITE,true);
    }
    sparkle((Vector2){p.x+.64f*r,p.y-.7f*r},hot ? 11 : 3+6*powf(fmaxf(0,cosf(phase)),6));
}

static void timer(Ui *ui, Layout *layout, Rectangle anchor, Action act, int ticks, int total)
{
    if (!visible(anchor)) return;
    Rectangle box = place(layout,anchor,114,52);
    if (!box.width) return;
    layout->placed[layout->used++] = box;
    Vector2 p = center(box);
    Rectangle pill = around(p,106,44);
    bool hot = ui_hover(ui,box);
    if (hot) ui->act = act;
    if (!ui->draw) return;

    Color accent = act.type == ACT_WORK_PANEL || act.type == ACT_MOVIE_PANEL ? UI_HONEY : UI_AQUA;
    DrawRectangleRounded(pill,1,12,UI_SEA);
    DrawRectangleRoundedLinesEx(pill,1,12,hot ? 4 : 2,hot ? WHITE : accent);
    Vector2 portrait = {p.x-31,p.y};
    if (act.type == ACT_LEASH_PANEL) leash_portrait(ui,act.value,portrait,33);
    else {
        Texture2D person = ui->art->people[act.type == ACT_SCHOOL_PANEL ? PUFF : act.value];
        DrawTexturePro(person,(Rectangle){0,0,person.width,person.height},
                       around(portrait,29,36),(Vector2){0},0,WHITE);
    }
    bool scaled = act.type == ACT_LEASH_PANEL || act.type == ACT_FIELDS ||
                  (act.type == ACT_WORK_PANEL && (is_bot(act.value) || is_officer(act.value))) ||
                  (act.type == ACT_TIKI_PANEL && act.value == SPONGEBOB && ui->game->day.tiki.phase == TIKI_SING);
    const char *label = total ? ui_countdown(scaled && ui->game->fast ? (ticks+19)/20 : ticks) :
                        act.type != ACT_TIKI_PANEL ? "Walking" :
                        ui->game->day.tiki.phase == TIKI_READY ? "Ready" : "Visit";
    Font f = ui->art->title;
    ui_text(ui,f,label,(Vector2){p.x+14,p.y-(total ? 4 : 0)},ui_fit(f,label,23,58),UI_CREAM);
    if (total) {
        Rectangle bar = {p.x-13,p.y+9,54,5};
        DrawRectangleRounded(bar,1,8,ColorAlpha(WHITE,.35f));
        bar.width *= 1-ticks/(float)total;
        if (bar.width > 0) DrawRectangleRounded(bar,1,8,accent);
    }
}

typedef struct { const char *label; Action act; } Choice;

static Texture2D choice_icon(const Art *art, Action act)
{
    if (act.type == ACT_BEACH_PANEL) return art->objects[GOO_SIGN];
    if (act.type == ACT_SCHOOL_PANEL) return art->objects[lot_kinds[school_lot(act.value)]];
    if (act.type == ACT_FIND) return art->objects[act.value];
    if (act.type == ACT_FISH_PANEL) return art->ui[UI_NET];
    if (act.type == ACT_FIELDS) return art->objects[FIELDS_SIGN];
    if (act.type == ACT_MOVIE_PANEL) return art->objects[CINEMA];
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
    default: return art->ui[UI_XP];
    }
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
        int site = g->day.builder > 0 ? g->day.builder : -g->day.builder;
        choices[count++] = (Choice){"Find work site",{ACT_FIND,lot_kinds[site-1]}};
    } else if (day_work_unlocked(&g->day,who))
        choices[count++] = (Choice){work_name(who),{ACT_WORK_PANEL,who}};
    if (who == DAVE && day_built(&g->day,CINEMA_LOT))
        choices[count++] = (Choice){"Popcorn outing",{ACT_MOVIE_PANEL,DAVE}};
    if (who == PLANKTON && day_built(&g->day,CHUM_LOT))
        choices[count++] = (Choice){"Talk to Karen",{ACT_KAREN,PLANKTON}};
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
    if (who == SPONGEBOB)
        for (int kind = LEASH_GARY; kind < LEASH_COUNT; ++kind)
            if (day_leash_unlocked(&g->day,kind))
                choices[count++] = (Choice){leash_title(kind),{ACT_LEASH_PANEL,kind}};
    return count;
}

static int row_height(int count)
{
    // Fit even the full SpongeBob menu between the banner and bottom controls.
    return count == MAX_CHOICES ? 42 : count == 7 ? 48 : 54;
}

void pin_activity_popup(Game *g)
{
    Choice choices[MAX_CHOICES];
    int count = choices_for(g,choices);
    g->activity_open = count > 0;
    if (!count) return;
    // Choose a side once, from the selected resident alone. A passing
    // neighbor, a new wish or a ready pickup must never move a button.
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
    // Prefer the nearer side when a wish sits beside the actor, leaving
    // the existing pickup or countdown beside the wish within reach.
    bool prefer_left = right-center(anchor).x > center(anchor).x-left+1;
    bool on_left = right+10+width > VIEW_W-9 || (prefer_left && left-10-width >= 153);
    float x = on_left ? left-10-width : right+10;
    float y = (top+anchor.y+anchor.height-height)*.5f;
    g->activity_box = (Rectangle){roundf(fminf(VIEW_W-9-width,fmaxf(153,x))),
                                  roundf(fminf(548-height,fmaxf(167,y))),width,height};
}

bool ui_activity_available(const Game *g, int who)
{
    return resident_available(g,who) && !enjoying_meal(g,who) && !g->day.visits[who] &&
           !day_working(&g->day,who) && day_trip(&g->day,who) < 0;
}

static void mode_time(const Ui *ui, Vector2 p, const char *mode, int ticks, bool free)
{
    Font f = ui->art->title;
    const char *status = ticks ? ui_countdown(ticks) : free ? "ready" : "busy";
    const char *text = TextFormat("%s %s",mode,status);
    ui_text(ui,f,text,p,ui_fit(f,text,17,75),ticks ? UI_HONEY : free ? UI_KELP : UI_CREAM);
}

static bool cooldown_line(const Ui *ui, Action act, Vector2 p)
{
    if (act.type == ACT_KAREN || act.type == ACT_FIND || act.type == ACT_BEACH_PANEL ||
        act.type == ACT_SCHOOL_PANEL || act.type == ACT_LAB_PANEL ||
        act.type == ACT_WORKSHOP || act.type == ACT_POLICE) return false;
    const Game *g = ui->game;
    const FirstDay *day = &g->day;
    if (act.type == ACT_LEASH_PANEL) {
        const LeashJob *job = &day->leash;
        bool current = job->kind == act.value;
        int ticks = current ? job->ticks : job->cooldown[act.value-1];
        if (!ticks && !current) return false;
        const char *time = ui_countdown(g->fast ? (ticks+19)/20 : ticks);
        const char *line = !current ? TextFormat("Cooldown %s",time) :
                           ticks ? TextFormat("%s left",time) : "Collect reward";
        ui_text(ui,ui->art->title,line,p,18,UI_HONEY);
        return true;
    }
    int who = act.value;
    bool fields = act.type == ACT_FIELDS;
    bool fish = act.type == ACT_FISH_PANEL || fields;
    bool spar = act.type == ACT_SPAR_PANEL;
    int ticks = act.type == ACT_MOVIE_PANEL ? day->movie_cooldown :
                fish ? day_fish_cooldown(day,who,false,fields) : day_work_cooldown(day,who,spar);
    if ((is_bot(who) || is_officer(who)) && g->fast) ticks = (ticks+19)/20;
    if (!fish && (who != SANDY || spar)) {
        if (!ticks) return false;
        ui_text(ui,ui->art->title,TextFormat("Cooldown %s",ui_countdown(ticks)),p,18,UI_HONEY);
        return true;
    }
    int team = fish ? day_fish_cooldown(day,who,true,fields) : day_work_cooldown(day,SANDY,true);
    if (!ticks && !team) return false;
    int partner = fish && who == SPONGEBOB ? PATRICK : SPONGEBOB;
    bool solo_free = ui_activity_available(g,who) && (fish || day->work[who].phase == WORK_IDLE);
    bool team_free = solo_free && ui_activity_available(g,partner) &&
                     (fish || day->work[partner].phase == WORK_IDLE);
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
    for (int i = 0; i < count; ++i) {
        Choice c = choices[i];
        Rectangle row = {box.x+7,box.y+34+i*step,box.width-14,step-5};
        bool blocked = who == DAVE && g->day.movie && c.act.type == ACT_WORK_PANEL;
        bool hot = !blocked && ui_hover(ui,row);
        if (hot) ui->act = c.act;
        if (!ui->draw) continue;
        Vector2 p = center(row);
        DrawRectangleRounded(row,.5f,12,hot ? (Color){24,129,150,255} : (Color){22,87,117,255});
        DrawRectangleRoundedLinesEx(row,.5f,12,hot ? 3 : 1,hot ? WHITE : UI_AQUA);
        float icon = fminf(42,row.height-2);
        Vector2 image = {row.x+26,p.y};
        if (c.act.type == ACT_LEASH_PANEL) leash_portrait(ui,c.act.value,image,icon);
        else ui_image(ui,choice_icon(ui->art,c.act),around(image,icon,icon),WHITE,true);
        Font f = ui->art->title;
        bool timed = cooldown_line(ui,c.act,(Vector2){p.x+12,p.y+10});
        if (blocked && !timed) {
            ui_text(ui,f,"Dave is busy",(Vector2){p.x+12,p.y+10},18,UI_HONEY);
            timed = true;
        }
        ui_text(ui,f,c.label,(Vector2){p.x+12,p.y-(timed ? 10 : 0)},
                ui_fit(f,c.label,timed ? 21 : 25,151),hot ? WHITE : UI_CREAM);
        if (!blocked) ui_text(ui,f,">",(Vector2){p.x+98,p.y},24,UI_HONEY);
    }
}

void activity_hud(Ui *ui)
{
    activity_hud_avoiding(ui,NULL,0);
}

void activity_hud_avoiding(Ui *ui, const Rectangle *pickups, int count)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    if (g->mode != STORY || g->tool != BROWSE || g->panel != NO_PANEL ||
        g->drag_food >= 0 || g->panning) return;
    bool gift = day_police_ready(d);
    bool active = gift || g->activity_open || d->moments || d->beach.kind || d->lagoon.phase || g->lagoon_walker ||
                  d->school.kind || d->lab_ticks ||
                  d->leash.kind || d->tiki.phase != TIKI_HOME || d->trips[0].members || d->trips[1].members;
    for (int i = 0; i < RESIDENT_COUNT && !active; ++i) active = d->work[i].phase != WORK_IDLE;
    if (!active) return;
    Layout layout = {0};
    for (int i = 0; i < count; ++i) layout.placed[layout.used++] = pickups[i];
    bool open = g->activity_open && g->focus_left > 0 && resident_available(g,g->focus_who);
    if (open) layout.placed[layout.used++] = g->activity_box;
    reserve_stations(&layout,g);
    layout.busy[layout.count++] = (Rectangle){262,110,756,52};
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!resident_available(g,i)) {
            if (lagoon_gate(g,i) > 0) layout.placed[layout.used++] = resident_box(g,i);
            continue;
        }
        layout.placed[layout.used++] = performance_box(g,i);
        if (day_hungry(d,i)) layout.placed[layout.used++] = wish_box(g,i);
    }
    if (d->work[PATRICK].phase == WORK_OUTSIDE)
        layout.placed[layout.used++] = building(g,PATRICK_LOT);
    if (g->gary.visible) layout.placed[layout.used++] = gary_box(g);
    bool fishing = day_present(d,PATRICK) && day_present(d,SQUIDWARD);
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        IndoorJob job = d->work[who];
        if (job.phase == WORK_IDLE || !day_work_unlocked(d,who)) continue;
        if (job.phase == WORK_READY || job.phase == WORK_SPAR_READY)
            reward(ui,&layout,resident_anchor(g,who),(Action){ACT_WORK_CLAIM,who});
        else if (who == DAVE && d->movie)
            timer(ui,&layout,building(g,CINEMA_LOT),(Action){ACT_MOVIE_PANEL,DAVE},
                  job.ticks,job.phase == WORK_GOING ? 0 : MOVIE_TICKS);
        else {
            bool walking = job.phase == WORK_GOING || job.phase == WORK_SPAR_GOING;
            bool outside = job.phase == WORK_OUTSIDE || job.phase == WORK_SPAR_GOING ||
                           job.phase == WORK_SPAR;
            Rectangle anchor = outside ? resident_anchor(g,who) : building(g,day_home_lot(who));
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
    if (open) popup(ui);
}
