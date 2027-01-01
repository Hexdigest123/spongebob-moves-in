/* The panel of an event and its button in the town (HEX-285, HEX-305): the counter and the current
 * goal, the jobs of everyone who helps, and the track of gifts. */
#include "ui/widgets.h"
#include "core/outfits.h"
#include "core/prizes.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// The supplied pictures of each event, and what its button says.
static const struct { UiImage button, unit, header; const char *label; } looks[SEASON_COUNT] = {
    [SEASON_WINTER] = {UI_HOLIDAYS, UI_BOTTLE, UI_SNOW_LIGHTS, "Holidays"}
};

UiImage season_unit(const FirstDay *day) { return looks[day->season.id].unit; }

static const Rectangle board = {62,52,1156,624};
static const Rectangle goal_box = {92,106,1096,116};
static const Rectangle track_box = {92,486,1096,170};
enum { HELPERS = 3, HELPER_WIDTH = 356, HELPER_HEIGHT = 240, HELPER_TOP = 234, HELPER_ROWS = 4 };

static void label(const Ui *ui, const char *s, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui->art->title;
    ui_text(ui,f,s,(Vector2){x,y},ui_fit(f,s,size,width),ink);
}

static void label_left(const Ui *ui, const char *s, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui->art->title;
    size = ui_fit(f,s,size,width);
    ui_text(ui,f,s,(Vector2){x+ui_measure(f,s,size).x/2,y},size,ink);
}

static void box(const Ui *ui, Rectangle r, Color edge, float line)
{
    if (!ui->draw) return;
    float round = 24/fminf(r.width,r.height);
    DrawRectangleRounded((Rectangle){r.x,r.y+4,r.width,r.height},round,12,UI_BARK);
    DrawRectangleRounded(r,round,12,UI_SEA);
    DrawRectangleRoundedLinesEx(r,round,12,line,edge);
}

static void meter(const Ui *ui, Rectangle r, float part)
{
    if (!ui->draw) return;
    DrawRectangleRounded(r,1,8,UI_INK);
    r.width *= fminf(1,fmaxf(0,part));
    if (r.width >= r.height) DrawRectangleRounded(r,1,8,UI_KELP);
}

/* ---- the goal ------------------------------------------------------------- */

typedef struct { const char *hint, *button; Action action; } Step;

static const char *treat_names(const SeasonDef *def)
{
    static char text[160];
    int last = -1, used = 0;
    for (int i = 0; i < FOOD_COUNT; ++i) if (def->treats[i]) last = i;
    *text = '\0';
    for (int i = 0; i < FOOD_COUNT && used < (int)sizeof text; ++i)
        if (def->treats[i])
            used += snprintf(text+used,sizeof text-used,"%s%s",!used ? "" : i == last ? " or " : ", ",recipes[i].name);
    return text;
}

// The jobs of a goal are waiting to be started, under way, or done and not collected yet.
static const char *job_hint(const FirstDay *d, const SeasonGoal *goal)
{
    const SeasonDef *def = season_def(d);
    int open = 0;
    bool ready = false;
    for (int i = 0; i < GOAL_JOBS && goal->tasks[i]; ++i) {
        const SeasonTask *task = &def->tasks[goal->tasks[i]-1];
        if (season_task(d,task->who) == task) ready |= day_job(d,task->who).phase == WORK_READY;
        else open += season_task_open(d,goal->tasks[i]-1);
    }
    if (open && goal->outfit)
        return TextFormat("Start the green job below. It earns an outfit: %s!",outfit_defs[goal->outfit-1].name);
    if (open) return open > 1 ? "Start the green jobs below." : "Start the green job below.";
    return ready ? "All done! Collect the reward below." : "The job is under way. The story goes on after it.";
}

static Step next_step(const Game *g, const SeasonGoal *goal)
{
    const FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    const Step shooter = {"Launch the bottles and send everyone on jobs. Each one counts.","Find shooter",{ACT_SEASON_FIND,0}};
    int missing = season_missing(d);
    if (missing >= 0)
        return (Step){TextFormat("The story goes on once %s lives here. Until then every bottle counts.",
                                 resident_names[missing]),"Find shooter",{ACT_SEASON_FIND,0}};
    if (season_untold(d)) return (Step){"Everyone has something to say about this.","Listen",{ACT_CLOSE,0}};
    if (!goal) return (Step){"You reached every goal! The gifts stay after the holidays.","Find shooter",{ACT_SEASON_FIND,0}};
    switch (goal->type) {
    case GOAL_TREATS:
        return (Step){TextFormat("Pick up %s.",treat_names(def)),"Find Bakery",{ACT_FIND,BAKERY}};
    case GOAL_WOOD:
        return (Step){"A new piece washes up every few minutes. Pick it up on the sand.","Town finds",{ACT_FINDS,0}};
    case GOAL_PLACE:
        return (Step){"It's free. Choose any clear spot, and move it whenever you like.","Choose spot",{ACT_SEASON_PLACE,0}};
    case GOAL_LAUNCH:
        return (Step){"Click the shooter to launch the first bottle.","Find shooter",{ACT_SEASON_FIND,0}};
    case GOAL_TOTAL: return shooter;
    default: break;
    }
    return (Step){job_hint(d,goal),NULL,{ACT_BLOCK,0}};
}

static void goal_card(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    const SeasonGoal *goal = season_goal(d);
    const float left = goal_box.x, top = goal_box.y;
    box(ui,goal_box,UI_BARK,4);
    if (ui->draw) {
        ui_image(ui,ui->art->ui[looks[d->season.id].unit],(Rectangle){left+18,top+10,46,96},WHITE,true);
        const char *count = TextFormat("%d",d->season.count);
        const bool shooter = d->season.placed != 0;
        label(ui,count,left+172,top+(shooter ? 34 : 44),196,46,UI_HONEY);
        label(ui,def->units[d->season.count != 1],left+172,top+(shooter ? 66 : 80),196,21,UI_CREAM);
        if (shooter) {
            const char *load = d->season.closed ? "Shooter closed" : d->season.loaded == def->load_limit ? "Shooter full" :
                TextFormat("Shooter %d / %d   next %s",d->season.loaded,def->load_limit,ui_countdown(d->season.loading));
            label(ui,load,left+172,top+92,202,18,d->season.loaded == def->load_limit ? UI_KELP : UI_AQUA);
        }
        DrawRectangle((int)left+286,(int)top+16,2,84,ColorAlpha(UI_AQUA,.4f));
    }
    Step step = d->season.closed ? (Step){"Your last rewards are safe. Close to return to town.","Close",{ACT_CLOSE,0}} :
                                   next_step(g,goal);
    const float middle = left+(step.button ? 584 : 688), width = step.button ? 550 : 760;
    if (ui->draw) {
        int total, done = season_progress(d,&total);
        const char *name = goal ? goal->name : "All the holiday decorations!";
        label(ui,goal ? TextFormat("Goal %d of %d",d->season.goal+1,def->goal_count) : "Every goal reached",
              middle,top+19,width,18,UI_AQUA);
        label(ui,name,middle,top+43,width,29,UI_CREAM);
        if (goal && total > 1) {
            meter(ui,(Rectangle){middle-176,top+66,270,13},(float)done/total);
            label(ui,TextFormat("%d / %d",done,total),middle+142,top+72,84,21,UI_HONEY);
        }
        label(ui,step.hint,middle,top+(goal && total > 1 ? 97 : 84),width,20,UI_CREAM);
    }
    // The story waits for a green one.
    const bool wanted = step.action.type == ACT_CLOSE || step.action.type == ACT_SEASON_PLACE;
    if (step.button)
        ui_bar_button(ui,wanted ? UI_GREEN : UI_BLUE,(Rectangle){left+876,top+27,202,62},step.button,step.action,true);
}

/* ---- the jobs ------------------------------------------------------------- */

// Everyone with a job in this event, in the order of its list.
static int helpers(const SeasonDef *def, int who[HELPERS])
{
    int count = 0;
    for (int i = 0; i < def->task_count; ++i) {
        int j = 0;
        while (j < count && who[j] != def->tasks[i].who) ++j;
        if (j == count && count < HELPERS) who[count++] = def->tasks[i].who;
    }
    return count;
}

// Why they can't start a job of the event now.
static const char *occupied(const Game *g, int who)
{
    const FirstDay *d = &g->day;
    if (g->meals[who].left) return "Enjoying a meal";
    if (g->receiving[who].left) return "Enjoying a gift";
    if (g->celebration_left[who]) return "Celebrating";
    int trip = day_trip(d,who);
    if (trip >= 0) return d->trips[trip].ticks ? "Out jellyfishing" : "Collect the catch first";
    if (snow_job(d,who).phase) return season_busy(g,who);
    if (day_job(d,who).phase == WORK_READY) return "Collect the reward first";
    if (tiki_busy(d,who)) return "At Ticki Tacka Town";
    if (lagoon_busy(d,who)) return "At Goo Lagoon";
    if (school_busy(d,who)) return "With Mrs. Puff";
    if (outing_busy(d,who)) return outing_defs[d->outing.kind].name;
    if (who == SPONGEBOB && d->leash.kind) return "Out on a walk";
    if (who == PATRICK && d->builder) return "Helping at a building site";
    if (day_job(d,who).phase != WORK_IDLE) return "Busy with other work";
    if (d->visits[who]) return "Visiting home";
    return !day_idle(d,who) || !resident_available(g,who) || reacting(g,who) ? "Busy for a moment" : NULL;
}

static void pay_strip(const Ui *ui, const SeasonTask *task, UiImage unit, float x, float y, bool clock)
{
    if (!ui->draw) return;
    const struct { UiImage icon; const char *text; } items[] = {
        {UI_TIMER,clock ? TextFormat("%d min",task->seconds/60) : NULL},
        {unit,task->count ? TextFormat("+%d",task->count) : NULL},
        {UI_COINS,task->reward.coins ? TextFormat("+%d",task->reward.coins) : NULL},
        {UI_XP,task->reward.xp ? TextFormat("+%d",task->reward.xp) : NULL}
    };
    Font f = ui->art->title;
    const float size = 17, icon = 20, gap = 14;
    float width = -gap;
    for (int i = 0; i < 4; ++i) if (items[i].text) width += icon+3+ui_measure(f,items[i].text,size).x+gap;
    x -= width/2;
    for (int i = 0; i < 4; ++i) {
        if (!items[i].text) continue;
        ui_image(ui,ui->art->ui[items[i].icon],(Rectangle){x,y-icon/2,icon,icon},WHITE,false);
        float w = ui_measure(f,items[i].text,size).x;
        ui_text(ui,f,items[i].text,(Vector2){x+icon+3+w/2,y},size,UI_HONEY);
        x += icon+3+w+gap;
    }
}

static void helper_card(Ui *ui, int who, Rectangle r)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    const UiImage unit = looks[d->season.id].unit;
    const bool here = day_present(d,who);
    const SeasonTask *task = season_task(d,who);
    const char *busy = here && !task ? occupied(g,who) : NULL;
    const float middle = r.x+r.width/2;
    box(ui,r,UI_BARK,3);
    if (ui->draw) {
        float height = 60, width = height*(who == PATRICK ? .84f : who == SQUIDWARD ? .43f : .8f);
        ui_figure(ui,who,(Rectangle){r.x+38-width/2,r.y-14,width,height},here ? WHITE : (Color){30,60,80,255});
        label_left(ui,resident_names[who],r.x+72,r.y+23,120,24,here ? UI_CREAM : UI_AQUA);
        if (busy) label(ui,busy,r.x+r.width-80,r.y+24,144,16,UI_CORAL);
    }
    if (!here) {
        label(ui,TextFormat("%s doesn't live here yet.",resident_names[who]),middle,r.y+124,r.width-40,21,UI_CREAM);
        label(ui,"Build a home first.",middle,r.y+152,r.width-40,19,UI_AQUA);
        return;
    }
    if (task) {
        IndoorJob job = day_job(d,who);
        const bool ready = job.phase == WORK_READY;
        label(ui,task->name,middle,r.y+78,r.width-32,24,UI_CREAM);
        pay_strip(ui,task,unit,middle,r.y+110,false);
        if (ready) {
            ui_bar_button(ui,UI_GREEN,(Rectangle){middle-110,r.y+144,220,64},"Collect",(Action){ACT_SEASON_CLAIM,who},true);
            return;
        }
        meter(ui,(Rectangle){middle-120,r.y+144,240,14},1-(float)job.ticks/(task->seconds*SIM_HZ));
        label(ui,ui_countdown(job.ticks),middle,r.y+185,200,36,UI_HONEY);
        label(ui,task->indoors ? heading_home(g,who) ? "On the way home" : "At home" : "In the streets",
              middle,r.y+216,200,18,UI_AQUA);
        return;
    }
    int open[HELPER_ROWS], count = 0;
    for (int i = 0; i < def->task_count && count < HELPER_ROWS; ++i)
        if (def->tasks[i].who == who && season_task_open(d,i)) open[count++] = i;
    if (!count) {
        label(ui,"Nothing to do right now.",middle,r.y+124,r.width-40,21,UI_CREAM);
        label(ui,d->season.closed || d->season.goal >= def->goal_count ? "" : "The next goals bring new jobs.",middle,r.y+152,r.width-40,19,UI_AQUA);
        return;
    }
    // One job of the story gets more room than a full list.
    const float step = count == 1 ? 92 : 48, first = r.y+44+(HELPER_HEIGHT-44-6-step*count)/2;
    for (int i = 0; i < count; ++i) {
        const SeasonTask *t = &def->tasks[open[i]];
        Rectangle row = {r.x+10,first+i*step,r.width-20,step-3};
        ui_bar_button(ui,t->opens ? UI_BLUE : UI_GREEN,row,NULL,(Action){ACT_SEASON_START,open[i]},!busy);
        label(ui,t->name,middle,row.y+row.height*(count == 1 ? .33f : .30f),row.width-56,count == 1 ? 24 : 19,
              busy ? (Color){220,210,190,230} : UI_CREAM);
        pay_strip(ui,t,unit,middle,row.y+row.height*(count == 1 ? .68f : .72f),true);
    }
}

/* ---- the gifts ------------------------------------------------------------ */

static bool secret(const SeasonDef *def, int reward) { return reward == def->reward_count-1; }

static void track(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    const int count = d->season.count;
    const float pitch = (track_box.width-24)/def->reward_count, top = track_box.y+44;
    const float first = track_box.x+12+pitch/2;
    box(ui,track_box,UI_BARK,4);
    int hover = -1, next = -1;
    bool ready = false;
    for (int i = 0; i < def->reward_count; ++i) {
        Rectangle cell = {first+i*pitch-pitch/2+3,top,pitch-6,78};
        const bool can = season_can_claim(d,i);
        ready |= can;
        if (next < 0 && count < def->rewards[i].count) next = i;
        if (!ui_hover(ui,cell)) continue;
        hover = i;
        if (can) ui->act = (Action){ACT_SEASON_REWARD,i};
    }
    if (ui->draw) {
        // The numbers rise evenly between two gifts, whatever they are apart.
        float reached = 0;
        for (int i = 0, from = 0; i < def->reward_count; from = def->rewards[i++].count)
            reached += fminf(1,fmaxf(0,(float)(count-from)/(def->rewards[i].count-from)));
        Rectangle line = {track_box.x+14,top+90,track_box.width-28,12};
        DrawRectangleRounded(line,1,8,UI_INK);
        // The first mark is half a gift from the start, the last one as far from the end.
        if (reached < def->reward_count) line.width = pitch*(reached < 1 ? .5f*reached : reached-.5f);
        if (line.width >= line.height) DrawRectangleRounded(line,1,8,UI_KELP);
        const float beat = .5f+.5f*sinf((g->clock.ticks%(2*SIM_HZ))*PI/SIM_HZ);
        for (int i = 0; i < def->reward_count; ++i) {
            const bool can = season_can_claim(d,i), taken = season_claimed(d,i), hidden = secret(def,i) && !can && !taken;
            const float x = first+i*pitch;
            Rectangle cell = {x-pitch/2+3,top-(can ? 4*beat : 0),pitch-6,78};
            DrawRectangleRounded(cell,.2f,8,can ? (Color){255,250,220,255} : taken ? (Color){196,232,236,255} : (Color){112,150,168,255});
            DrawRectangleRoundedLinesEx(cell,.2f,8,can || hover == i ? 4 : 2,can ? UI_HONEY : hover == i ? WHITE : UI_BARK);
            Rectangle picture = {cell.x+6,cell.y+6,cell.width-12,cell.height-12};
            Color tint = can || taken ? WHITE : (Color){150,160,175,255};
            if (hidden) ui_image(ui,ui->art->ui[UI_MYSTERY],picture,WHITE,false);
            else ui_image(ui,ui->art->objects[def->rewards[i].kind],picture,tint,true);
            if (taken) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){cell.x+cell.width-24,cell.y+cell.height-24,28,28},WHITE,true);
            DrawCircleV((Vector2){x,top+96},9,UI_INK);
            DrawCircleV((Vector2){x,top+96},6,count >= def->rewards[i].count ? UI_KELP : UI_SEA);
            label(ui,TextFormat("%d",def->rewards[i].count),x,top+113,pitch-6,18,count >= def->rewards[i].count ? UI_KELP : UI_CREAM);
        }
        const int shown = hover >= 0 ? hover : next;
        const char *text = "Every gift is yours!";
        if (hover < 0 && ready) text = "A gift is ready! Click it to take it.";
        else if (shown >= 0) {
            const bool hidden = secret(def,shown) && count < def->rewards[shown].count;
            const char *name = hidden ? "The big Secret Decoration" : catalog[def->rewards[shown].kind].name;
            int left = def->rewards[shown].count-count;
            text = season_claimed(d,shown) ? TextFormat("%s   /   Yours for good",name) :
                   left <= 0 ? TextFormat("%s   /   Click to take it!",name) :
                   TextFormat("%s%s   /   %d more %s",hover < 0 ? "Next: " : "",name,left,def->units[left != 1]);
        }
        label_left(ui,text,track_box.x+20,track_box.y+23,810,22,ready && hover < 0 ? UI_HONEY : UI_CREAM);
    }
    if (prize_count(d,-1))
        ui_bar_button(ui,UI_BLUE,(Rectangle){track_box.x+track_box.width-222,track_box.y+4,210,38},
                      TextFormat("Prize storage (%d)",prizes_stored(d,-1)),(Action){ACT_SEASON_STORAGE,0},true);
}

/* ---- together ------------------------------------------------------------- */

void season_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    if (!def) return;
    ui_panel(ui,board);
    ui_plank(ui,(Rectangle){356,16,568,82});
    if (ui->draw) {
        Texture2D lights = ui->art->ui[looks[d->season.id].header];
        ui_image(ui,lights,(Rectangle){372,-2,536,60},WHITE,false);
        label(ui,def->name,640,62,520,36,UI_CREAM);
        const int left = season_days_left(d,g->local_date);
        label(ui,left > 1 ? TextFormat("%d days left",left) : left ? "Last day!" : "The holidays are over",
              1012,82,176,24,left > 1 ? UI_CREAM : UI_HONEY);
    }
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1192,70},78,NULL,(Action){ACT_CLOSE,0},true);
    if (snow_open(d) || snow_pay_waiting(d))
        ui_bar_button(ui,UI_BLUE,(Rectangle){97,54,220,48},snow_pay_waiting(d) ? "Snow Wars!" : "Snow Wars",
                      (Action){ACT_SNOW,0},true);
    goal_card(ui);
    int who[HELPERS], count = helpers(def,who);
    for (int i = 0; i < count; ++i)
        helper_card(ui,who[i],(Rectangle){goal_box.x+i*(HELPER_WIDTH+14),HELPER_TOP,HELPER_WIDTH,HELPER_HEIGHT});
    track(ui);
}

Rectangle season_button_box(void)
{
    Rectangle view = view_bounds();
    return (Rectangle){1177-view.x,104+view.y,96,108};
}

// Stan only comes with the shooter, so the event has a button of its own.
void season_button(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    if (g->drag_food >= 0 || (!season_running(d) && !snow_pay_waiting(d))) return;
    Rectangle r = season_button_box();
    Vector2 p = {r.x+r.width/2,r.y+44};
    if (!season_running(d)) {
        ui_icon_button(ui,UI_HOLIDAYS,GLYPH_NONE,p,84,"Snow Wars",(Action){ACT_SNOW,0},true);
        return;
    }
    bool gift = season_gift_ready(g);
    ui_icon_button(ui,looks[d->season.id].button,GLYPH_NONE,p,84,looks[d->season.id].label,(Action){ACT_SEASON,0},true);
    if (!ui->draw || !gift) return;
    Vector2 dot = {p.x+30,p.y-30};
    DrawCircleV(dot,15,UI_INK);
    DrawCircleV(dot,13,UI_HONEY);
    DrawCircleV(dot,10,RED);
    ui_text(ui,ui->art->title,"!",dot,20,UI_CREAM);
}

/* ---- Snow Wars ------------------------------------------------------------ */

static void snow_portrait(const Ui *ui, int who, float x, float y, float height, Color tint)
{
    float width = height*(who == PATRICK ? .84f : who == SQUIDWARD ? .43f : who == PLANKTON ? .5f :
                          who == SANDY ? .97f : .8f);
    ui_figure(ui,who,(Rectangle){x-width/2,y,width,height},tint);
}

static void snow_row(Ui *ui, int task, bool done, float y)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const SnowTask *t = &snow_tasks[task];
    int who = t->who;
    bool active = snow_task(d,who) == t;
    IndoorJob job = snow_job(d,who);
    bool ready = active && job.phase == WORK_READY;
    bool start = !done && !active && snow_task_open(d,task) && snow_can_send(g,who);
    Color trim = ready ? UI_HONEY : done ? UI_KELP : UI_AQUA;
    box(ui,(Rectangle){102,y,681,56},trim,2);
    if (ui->draw) {
        snow_portrait(ui,who,136,y+3,50,WHITE);
        label_left(ui,t->name,170,y+16,430,23,done ? UI_KELP : UI_CREAM);
        const char *pay = t->reward.coins ? TextFormat("%d coins   %d XP",t->reward.coins,t->reward.xp) :
                                           TextFormat("%d XP",t->reward.xp);
        label_left(ui,TextFormat("%s   /   %d min   /   %s",catalog[t->target].name,t->seconds/60,pay),
                   170,y+40,425,18,UI_HONEY);
    }
    if (ready || start) {
        ui_bar_button(ui,ready ? UI_GREEN : UI_BLUE,(Rectangle){608,y+3,166,50},ready ? "Collect" : "Start",
                      ready ? (Action){ACT_SNOW_CLAIM,who} : (Action){ACT_SNOW_START,task},true);
    } else {
        const char *status = done ? "Done" : !active && t->target == FORT_SQUIDWARD &&
            d->snow.fort == FORT_STORED ? "Place Fort first" : !active ? "Busy" :
            job.phase != WORK_GOING ? ui_countdown(job.ticks) : snow_hand(d,who)->ticks ? "On the way" : "Returning";
        label(ui,status,690,y+28,150,24,trim);
    }
}

static void snow_jobs(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    const SnowGoal *goal = snow_goal(d);
    int scene = snow_dialogue(d);
    if (!snow_open(d)) {
        label(ui,"The snow has melted",443,163,638,36,UI_CREAM);
        label(ui,"Collect your rewards. Snow Wars returns next winter.",443,215,640,24,UI_HONEY);
        int row = 0;
        for (int i = 0; i < SNOW_HANDS; ++i)
            if (d->snow.hands[i].task) snow_row(ui,d->snow.hands[i].task,false,267+75*row++);
        return;
    }
    if (goal) {
        int step = d->snow.step ? d->snow.step : 1;
        label(ui,TextFormat("Step %d of %d    /    25 coins + 25 XP per goal",step,SNOW_STEPS),443,126,644,23,UI_HONEY);
        label(ui,goal->name,443,165,652,32,UI_CREAM);
    }
    bool restore = d->snow.fort == FORT_STORED;
    int gift = goal ? goal->gift : restore ? FORT_SQUIDWARD : 0;
    if (scene || !goal || gift) {
        int kind = gift ? gift : FORT_SQUIDWARD;
        if (ui->draw) ui_image(ui,ui->art->objects[kind],(Rectangle){261,202,364,230},WHITE,true);
        if (scene) {
            label(ui,"Back in town, your neighbors have something to say.",443,469,643,25,UI_CREAM);
            ui_bar_button(ui,UI_GREEN,(Rectangle){291,502,304,68},"Back to town",(Action){ACT_CLOSE,0},true);
        } else if (gift) {
            bool stored = restore || prizes_stored(d,kind);
            label(ui,stored ? TextFormat("%s is in storage.",catalog[kind].name) : "Your goal reward needs room in the wallet.",
                  443,467,625,27,UI_CREAM);
            if (stored) ui_bar_button(ui,UI_GREEN,(Rectangle){291,502,304,68},"Place for free",
                                      (Action){ACT_SNOW_PLACE,kind},true);
            else ui_bar_button(ui,UI_BLUE,(Rectangle){291,502,304,68},"Back to town",(Action){ACT_CLOSE,0},true);
        } else {
            label(ui,"Snow Wars complete!",443,153,640,36,UI_HONEY);
            label(ui,"The Fort makes its own snow all year.",443,481,640,27,UI_CREAM);
            label(ui,"Click it in town to collect rent, move it or put it away.",443,531,648,23,UI_AQUA);
        }
        return;
    }
    int rows = 0;
    while (rows < SNOW_ROWS && goal->tasks[rows]) ++rows;
    // Keep completed visitors' pickups accessible while the Fort is put away.
    if (restore) {
        label(ui,"Fort Squidward is in storage.",443,250,648,27,UI_CREAM);
        ui_bar_button(ui,UI_GREEN,(Rectangle){291,292,304,68},"Place for free",
                      (Action){ACT_SNOW_PLACE,FORT_SQUIDWARD},true);
    }
    if (!restore && rows <= 2 && ui->draw) {
        int kind = snow_tasks[goal->tasks[0]].target;
        ui_image(ui,ui->art->objects[kind],(Rectangle){290,201,304,186},WHITE,true);
    }
    for (int i = 0; i < rows; ++i)
        snow_row(ui,goal->tasks[i],d->snow.done & (1<<i),(rows <= 2 ? 414 : 195)+(d->snow.owed ? 60 : 64)*i);
    if (rows <= 2)
        label(ui,"Watch in town and click a timer to come back here.",443,585,642,22,UI_AQUA);
}

static void snow_pairs(Ui *ui)
{
    static const int cast[] = {SPONGEBOB,PATRICK,SQUIDWARD,PLANKTON,KRABS,SANDY};
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const SnowWars *s = &d->snow;
    bool open = snow_fights_open(d), playing = s->fighters != 0;
    int first = g->snow_pick-1;
    label(ui,"Snowball Fight!",997,139,337,35,UI_HONEY);
    label(ui,"1 hour   /   65 coins + 14 XP each",997,179,340,21,UI_CREAM);
    const char *hint = playing ? (s->fight_ticks ? TextFormat("Time left: %s",ui_countdown(s->fight_ticks)) :
                                   "Collect your rewards") :
                       !snow_open(d) ? "Back next winter" : !open ? "Finish step 3 to play" :
                       s->fight_pause ? TextFormat("Play again in %s",ui_countdown(s->fight_pause)) :
                       first < 0 ? "Choose the first player" : "Pick a rival to start!";
    label(ui,hint,997,219,340,23,UI_AQUA);
    for (int i = 0; i < 6; ++i) {
        int who = cast[i];
        bool here = snow_fighter(d,who), selected = first == who;
        bool fighter = playing && !snow_hand(d,who) && snow_job(d,who).phase;
        bool claim = fighter && !s->fight_ticks;
        bool pick = open && !playing && !s->fight_pause && here && (selected || snow_can_send(g,who));
        float x = 915+164*(i%2), y = 243+124*(i/2);
        if (ui->draw) snow_portrait(ui,who,x,y,69,here ? WHITE : UI_INK);
        const char *name = claim ? "Collect" : selected ? "Cancel" : !here ? "Away" :
                           open && !playing && !s->fight_pause && !pick ? "Busy" : resident_names[who];
        ActionType action = claim ? ACT_SNOW_CLAIM : first < 0 || selected ? ACT_SNOW_PICK : ACT_SNOW_FIGHT;
        ui_bar_button(ui,claim || selected ? UI_GREEN : UI_BLUE,(Rectangle){x-79,y+69,158,48},name,
                      (Action){action,who},claim || pick);
    }
}

void snow_panel(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    ui_panel(ui,board);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1192,70},78,NULL,(Action){ACT_CLOSE,0},true);
    box(ui,(Rectangle){85,106,715,540},UI_TEAK,4);
    box(ui,(Rectangle){813,106,369,540},UI_TEAK,4);
    snow_jobs(ui);
    snow_pairs(ui);
    if (d->snow.owed) {
        const char *trees = d->snow.owed == 3 ? "Pink Coral Tree and Silver Tree" :
                            d->snow.owed == 1 ? "Pink Coral Tree" : "Silver Tree";
        label(ui,TextFormat("Prize storage full. Still owed: %s.",trees),443,630,659,21,UI_HONEY);
    }
    if (ui->game->level_ticks) {
        // The banner replaces the lights. Keep both lines above the flying rewards.
        pickup_effects(ui);
        level_banner(ui,30);
        ui_plank(ui,(Rectangle){356,62,568,36});
        label(ui,"Snow Wars",640,79,520,30,UI_CREAM);
    } else {
        ui_plank(ui,(Rectangle){356,16,568,82});
        if (ui->draw) ui_image(ui,ui->art->ui[UI_SNOW_LIGHTS],(Rectangle){372,-2,536,60},WHITE,false);
        label(ui,"Snow Wars",640,62,520,42,UI_CREAM);
    }
    if (season_running(d))
        ui_bar_button(ui,UI_BLUE,(Rectangle){97,54,220,48},"Holidays",(Action){ACT_SEASON,0},true);
}
